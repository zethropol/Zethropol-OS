use crate::hardware::storage::StorageInfo;
use serde::Deserialize;
use std::process::Command;

#[derive(Deserialize)]
struct SmartctlOutput {
    smart_status: Option<SmartStatus>,
    temperature: Option<SmartTemperature>,
    nvme_smart_health_information_log: Option<NvmeHealth>,
    nvme_error_information_log: Option<NvmeErrorInformationLog>,
    nvme_self_test_log: Option<NvmeSelfTestLog>,
    ata_smart_attributes: Option<AtaSmartAttributes>,
    ata_smart_data: Option<AtaSmartData>,
}

#[derive(Deserialize)]
struct SmartStatus {
    passed: bool,
}

#[derive(Deserialize)]
struct SmartTemperature {
    current: Option<f64>,
}

#[derive(Deserialize, Default)]
struct NvmeHealth {
    #[serde(default)]
    critical_warning: u64,
    #[serde(default)]
    temperature: f64,
    #[serde(default)]
    available_spare: f64,
    #[serde(default)]
    percentage_used: f64,
    #[serde(default)]
    unsafe_shutdowns: u64,
    #[serde(default)]
    media_errors: u64,
    #[serde(default)]
    num_err_log_entries: u64,
}

#[derive(Deserialize, Default)]
struct NvmeErrorInformationLog {
    #[serde(default)]
    table: Vec<NvmeErrorEntry>,
}

#[derive(Deserialize, Default)]
struct NvmeErrorEntry {
    #[serde(default)]
    status_field: Option<NvmeErrorStatusField>,
}

#[derive(Deserialize, Default)]
struct NvmeErrorStatusField {
    #[serde(default)]
    status_code: u64,
    #[serde(default)]
    string: String,
}

#[derive(Deserialize, Default)]
struct NvmeSelfTestLog {
    #[serde(default)]
    current_self_test_operation: Option<SmartctlSelfTestOperation>,
}

#[derive(Deserialize, Default)]
struct SmartctlSelfTestOperation {
    #[serde(default)]
    string: String,
}

#[derive(Deserialize, Default)]
struct AtaSmartAttributes {
    #[serde(default)]
    table: Vec<AtaSmartAttribute>,
}

#[derive(Deserialize)]
struct AtaSmartAttribute {
    id: u64,
    #[serde(default)]
    raw: AtaSmartRaw,
}

#[derive(Deserialize, Default)]
struct AtaSmartRaw {
    #[serde(default)]
    value: u64,
}

#[derive(Deserialize)]
struct AtaSmartData {
    self_test: Option<AtaSelfTest>,
}

#[derive(Deserialize)]
struct AtaSelfTest {
    status: Option<SmartctlSelfTestOperation>,
}

pub struct StorageDiagnostics {
    pub health_status: String,
    pub temperature_c: Option<f64>,
    pub percentage_used: Option<f64>,
    pub available_spare_percent: Option<f64>,
    pub media_data_integrity_errors: Option<u64>,
    pub unsafe_shutdowns: Option<u64>,
    pub error_log_entries: Option<u64>,
    pub unsafe_shutdowns_status: String,
    pub error_log_status: String,
    pub self_test_status: String,
}

pub fn assess_storage(storage: Option<&StorageInfo>) -> StorageDiagnostics {
    let device_path = match storage {
        Some(storage) => &storage.device_path,
        None => return unavailable_storage_diagnostics("storage device unavailable"),
    };

    // Inventory reads must never open an authorization dialog. Restricted SMART
    // data stays unavailable; elevated diagnostics belong to an explicit action.
    let output = match Command::new("smartctl")
        .args(["-a", "-j", device_path])
        .output()
    {
        Ok(output) => output,
        Err(_) => return unavailable_storage_diagnostics("smartctl unavailable"),
    };

    parse_smartctl_json(&output.stdout)
}

pub fn parse_smartctl_json(bytes: &[u8]) -> StorageDiagnostics {
    let data: SmartctlOutput = match serde_json::from_slice(bytes) {
        Ok(data) => data,
        Err(_) => return unavailable_storage_diagnostics("smartctl JSON unavailable"),
    };

    if let Some(health) = data.nvme_smart_health_information_log.as_ref() {
        return evaluate_nvme(&data, health);
    }

    if let Some(ata) = data.ata_smart_attributes.as_ref() {
        return evaluate_ata(&data, ata);
    }

    let health_status = match data.smart_status {
        Some(status) if status.passed => "ok: SMART health passed".to_string(),
        Some(_) => "warning: SMART health failed".to_string(),
        None => "unknown: SMART health unavailable".to_string(),
    };

    let temperature_c = data.temperature.and_then(|t| t.current);
    let self_test_status = data
        .ata_smart_data
        .and_then(|d| d.self_test)
        .and_then(|s| s.status)
        .map(|s| s.string)
        .unwrap_or_else(|| "unknown: self-test status unavailable".to_string());

    StorageDiagnostics {
        health_status,
        temperature_c,
        percentage_used: None,
        available_spare_percent: None,
        media_data_integrity_errors: None,
        unsafe_shutdowns: None,
        error_log_entries: None,
        unsafe_shutdowns_status: "unknown: unsafe shutdown count unavailable".to_string(),
        error_log_status: "unknown: error log count unavailable".to_string(),
        self_test_status,
    }
}

fn evaluate_nvme(data: &SmartctlOutput, health: &NvmeHealth) -> StorageDiagnostics {
    let health_status = if health.critical_warning != 0 {
        format!(
            "warning: SMART critical warning 0x{:02x}",
            health.critical_warning
        )
    } else if data.smart_status.as_ref().is_some_and(|s| !s.passed) {
        "warning: SMART health failed".to_string()
    } else if health.media_errors > 0 {
        format!(
            "warning: NVMe media/data integrity errors ({})",
            health.media_errors
        )
    } else if health.available_spare <= 10.0 {
        format!(
            "warning: NVMe available spare critically low ({:.0}%)",
            health.available_spare
        )
    } else if health.percentage_used >= 95.0 {
        format!(
            "warning: NVMe wear level critical ({:.0}% used)",
            health.percentage_used
        )
    } else if health.temperature >= 70.0 {
        format!(
            "warning: NVMe temperature high ({:.0} C)",
            health.temperature
        )
    } else if health.percentage_used >= 80.0 {
        format!(
            "attention: NVMe wear level elevated ({:.0}% used)",
            health.percentage_used
        )
    } else if health.temperature >= 60.0 {
        format!(
            "attention: NVMe temperature elevated ({:.0} C)",
            health.temperature
        )
    } else if data.smart_status.as_ref().is_some_and(|s| s.passed) {
        "ok: SMART health passed".to_string()
    } else {
        "unknown: SMART health unavailable".to_string()
    };

    let unsafe_shutdowns_status = if health.unsafe_shutdowns == 0 {
        "ok: no unsafe shutdowns".to_string()
    } else {
        format!("info: {} unsafe shutdowns recorded", health.unsafe_shutdowns)
    };

    let error_log_status = match (
        health.num_err_log_entries,
        data.nvme_error_information_log.as_ref(),
    ) {
        (0, _) => "ok: no error log entries".to_string(),
        (value, Some(log))
            if !log.table.is_empty()
                && log.table.iter().all(|entry| {
                    entry
                        .status_field
                        .as_ref()
                        .is_some_and(|sf| sf.status_code == 2)
                }) =>
        {
            format!(
                "info: {value} NVMe error log entries recorded; entries report Invalid Field in Command"
            )
        }
        (value, Some(log)) => {
            let latest = log
                .table
                .first()
                .and_then(|entry| entry.status_field.as_ref())
                .map(|sf| sf.string.as_str())
                .filter(|s| !s.is_empty())
                .unwrap_or("unavailable");
            let latest_lower = latest.to_ascii_lowercase();
            let severe = health.media_errors > 0
                || latest_lower.contains("media")
                || latest_lower.contains("unrecovered")
                || latest_lower.contains("internal")
                || latest_lower.contains("integrity");
            let prefix = if severe { "warning" } else { "info" };
            format!("{prefix}: {value} NVMe error log entries recorded; latest status: {latest}")
        }
        (value, None) => format!("info: {value} NVMe error log entries recorded"),
    };

    let self_test_status = data
        .nvme_self_test_log
        .as_ref()
        .and_then(|value| value.current_self_test_operation.as_ref())
        .map(|op| op.string.clone())
        .filter(|s| !s.is_empty())
        .unwrap_or_else(|| "unknown: self-test status unavailable".to_string());

    StorageDiagnostics {
        health_status,
        temperature_c: Some(health.temperature),
        percentage_used: Some(health.percentage_used),
        available_spare_percent: Some(health.available_spare),
        media_data_integrity_errors: Some(health.media_errors),
        unsafe_shutdowns: Some(health.unsafe_shutdowns),
        error_log_entries: Some(health.num_err_log_entries),
        unsafe_shutdowns_status,
        error_log_status,
        self_test_status,
    }
}

fn evaluate_ata(data: &SmartctlOutput, ata: &AtaSmartAttributes) -> StorageDiagnostics {
    let attr_raw = |id: u64| -> Option<u64> {
        ata.table
            .iter()
            .find(|attr| attr.id == id)
            .map(|attr| attr.raw.value)
    };

    let reallocated = attr_raw(5).unwrap_or(0);
    let pending = attr_raw(197).unwrap_or(0);
    let uncorrectable = attr_raw(198).unwrap_or(0);
    let bad_sectors = reallocated
        .saturating_add(pending)
        .saturating_add(uncorrectable);

    let temperature_c = data
        .temperature
        .as_ref()
        .and_then(|t| t.current)
        .or_else(|| attr_raw(194).map(|v| (v & 0xff) as f64));

    let unsafe_shutdowns = attr_raw(192).or_else(|| attr_raw(174));

    let health_status = if data.smart_status.as_ref().is_some_and(|s| !s.passed) {
        "warning: SMART health failed".to_string()
    } else if bad_sectors > 0 {
        format!("warning: SATA SMART bad/pending sectors detected ({bad_sectors})")
    } else if temperature_c.is_some_and(|t| t >= 60.0) {
        format!(
            "warning: SATA temperature high ({:.0} C)",
            temperature_c.unwrap_or_default()
        )
    } else if temperature_c.is_some_and(|t| t >= 50.0) {
        format!(
            "attention: SATA temperature elevated ({:.0} C)",
            temperature_c.unwrap_or_default()
        )
    } else if data.smart_status.as_ref().is_some_and(|s| s.passed) {
        "ok: SMART health passed".to_string()
    } else {
        "unknown: SMART health unavailable".to_string()
    };

    let unsafe_shutdowns_status = match unsafe_shutdowns {
        Some(0) => "ok: no unsafe shutdowns".to_string(),
        Some(value) => format!("info: {value} unsafe shutdowns recorded"),
        None => "unknown: unsafe shutdown count unavailable".to_string(),
    };

    let self_test_status = data
        .ata_smart_data
        .as_ref()
        .and_then(|d| d.self_test.as_ref())
        .and_then(|s| s.status.as_ref())
        .map(|s| s.string.clone())
        .unwrap_or_else(|| "unknown: self-test status unavailable".to_string());

    StorageDiagnostics {
        health_status,
        temperature_c,
        percentage_used: None,
        available_spare_percent: None,
        media_data_integrity_errors: Some(bad_sectors),
        unsafe_shutdowns,
        error_log_entries: None,
        unsafe_shutdowns_status,
        error_log_status: if bad_sectors > 0 {
            format!("warning: SATA SMART recorded {bad_sectors} bad/pending sectors")
        } else {
            "ok: no SATA sector errors".to_string()
        },
        self_test_status,
    }
}

fn unavailable_storage_diagnostics(reason: &str) -> StorageDiagnostics {
    StorageDiagnostics {
        health_status: format!("unknown: {}", reason),
        temperature_c: None,
        percentage_used: None,
        available_spare_percent: None,
        media_data_integrity_errors: None,
        unsafe_shutdowns: None,
        error_log_entries: None,
        unsafe_shutdowns_status: "unknown".to_string(),
        error_log_status: "unknown".to_string(),
        self_test_status: "unknown".to_string(),
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn parses_healthy_nvme_smart_json() {
        let json = br#"{
            "smart_status": { "passed": true },
            "nvme_smart_health_information_log": {
                "critical_warning": 0,
                "temperature": 38,
                "available_spare": 100,
                "percentage_used": 4,
                "unsafe_shutdowns": 0,
                "media_errors": 0,
                "num_err_log_entries": 0
            },
            "nvme_self_test_log": {
                "current_self_test_operation": { "string": "No self-test in progress" }
            }
        }"#;

        let diag = parse_smartctl_json(json);
        assert_eq!(diag.health_status, "ok: SMART health passed");
        assert_eq!(diag.temperature_c, Some(38.0));
        assert_eq!(diag.percentage_used, Some(4.0));
        assert_eq!(diag.available_spare_percent, Some(100.0));
        assert_eq!(diag.media_data_integrity_errors, Some(0));
        assert_eq!(diag.unsafe_shutdowns_status, "ok: no unsafe shutdowns");
        assert_eq!(diag.error_log_status, "ok: no error log entries");
    }

    #[test]
    fn flags_nvme_media_errors_and_severe_error_log() {
        let json = br#"{
            "smart_status": { "passed": true },
            "nvme_smart_health_information_log": {
                "critical_warning": 0,
                "temperature": 42,
                "available_spare": 100,
                "percentage_used": 10,
                "unsafe_shutdowns": 3,
                "media_errors": 2,
                "num_err_log_entries": 2
            },
            "nvme_error_information_log": {
                "table": [
                    { "status_field": { "status_code": 129, "string": "Unrecovered Read Error" } }
                ]
            }
        }"#;

        let diag = parse_smartctl_json(json);
        assert!(diag.health_status.starts_with("warning: NVMe media/data integrity errors"));
        assert!(diag.error_log_status.starts_with("warning:"));
        assert!(diag.error_log_status.contains("Unrecovered Read Error"));
    }

    #[test]
    fn flags_nvme_wear_and_spare_thresholds() {
        let elevated = br#"{
            "smart_status": { "passed": true },
            "nvme_smart_health_information_log": {
                "critical_warning": 0,
                "temperature": 40,
                "available_spare": 80,
                "percentage_used": 85,
                "unsafe_shutdowns": 0,
                "media_errors": 0,
                "num_err_log_entries": 0
            }
        }"#;
        assert!(parse_smartctl_json(elevated)
            .health_status
            .starts_with("attention: NVMe wear level elevated"));

        let low_spare = br#"{
            "smart_status": { "passed": true },
            "nvme_smart_health_information_log": {
                "critical_warning": 0,
                "temperature": 40,
                "available_spare": 8,
                "percentage_used": 50,
                "unsafe_shutdowns": 0,
                "media_errors": 0,
                "num_err_log_entries": 0
            }
        }"#;
        assert!(parse_smartctl_json(low_spare)
            .health_status
            .starts_with("warning: NVMe available spare critically low"));
    }

    #[test]
    fn parses_healthy_and_failing_sata_ata_smart_json() {
        let healthy = br#"{
            "smart_status": { "passed": true },
            "temperature": { "current": 34 },
            "ata_smart_attributes": {
                "table": [
                    { "id": 5, "raw": { "value": 0 } },
                    { "id": 197, "raw": { "value": 0 } },
                    { "id": 198, "raw": { "value": 0 } }
                ]
            }
        }"#;
        let ok = parse_smartctl_json(healthy);
        assert_eq!(ok.health_status, "ok: SMART health passed");
        assert_eq!(ok.temperature_c, Some(34.0));
        assert_eq!(ok.media_data_integrity_errors, Some(0));

        let failing = br#"{
            "smart_status": { "passed": true },
            "temperature": { "current": 39 },
            "ata_smart_attributes": {
                "table": [
                    { "id": 5, "raw": { "value": 4 } },
                    { "id": 197, "raw": { "value": 1 } },
                    { "id": 198, "raw": { "value": 0 } }
                ]
            }
        }"#;
        let bad = parse_smartctl_json(failing);
        assert!(bad
            .health_status
            .starts_with("warning: SATA SMART bad/pending sectors detected (5)"));
        assert_eq!(bad.media_data_integrity_errors, Some(5));
        assert!(bad.error_log_status.starts_with("warning:"));
    }

    #[test]
    fn parses_nvme_json_with_missing_error_table_and_self_test_op() {
        let wd_sn530 = br#"{
            "smart_status": { "passed": true },
            "nvme_smart_health_information_log": {
                "critical_warning": 0,
                "temperature": 37,
                "available_spare": 100,
                "percentage_used": 4,
                "unsafe_shutdowns": 12,
                "media_errors": 0,
                "num_err_log_entries": 0
            },
            "nvme_error_information_log": { "size": 256, "read": 0 },
            "nvme_self_test_log": {}
        }"#;
        let diag = parse_smartctl_json(wd_sn530);
        assert_eq!(diag.health_status, "ok: SMART health passed");
        assert_eq!(diag.temperature_c, Some(37.0));
        assert_eq!(diag.percentage_used, Some(4.0));
        assert_eq!(diag.available_spare_percent, Some(100.0));
        assert_eq!(diag.media_data_integrity_errors, Some(0));
        assert_eq!(diag.unsafe_shutdowns, Some(12));
        assert_eq!(diag.error_log_entries, Some(0));
    }

    #[test]
    fn invalid_json_returns_unknown() {
        let diag = parse_smartctl_json(b"not-json");
        assert!(diag.health_status.starts_with("unknown:"));
    }
}
