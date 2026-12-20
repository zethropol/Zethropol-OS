use crate::hardware::cpu::CpuInfo;
use crate::hardware::diagnostics::StorageDiagnostics;
use crate::hardware::gpu::GpuInfo;
use crate::hardware::memory::MemoryInfo;
use crate::hardware::network::{NetworkInfo, is_interface_link_up};
use crate::hardware::storage::StorageInfo;
use serde::Deserialize;
use sha2::{Digest, Sha256};
use std::process::Command;

#[derive(Deserialize)]
struct FwupdRoot {
    #[serde(rename = "Devices")]
    devices: Vec<FwupdDevice>,
}

#[derive(Deserialize)]
struct FwupdDevice {
    #[serde(rename = "Name")]
    name: Option<String>,
    #[serde(rename = "Flags", default)]
    flags: Vec<String>,
}

pub struct HardwareAssessment {
    pub cpu_status: String,
    pub gpu_status: String,
    pub gpu_capability_status: String,
    pub driver_status: String,
    pub firmware_status: String,
    pub memory_status: String,
    pub storage_status: String,
    pub network_status: String,
    pub performance_power_status: String,
    pub recommendations: Vec<String>,
    pub overall_status: String,
}

pub fn assess(
    cpu: &CpuInfo,
    gpu: Option<&GpuInfo>,
    memory: &MemoryInfo,
    storage: Option<&StorageInfo>,
    network: &NetworkInfo,
    storage_diagnostics: &StorageDiagnostics,
) -> HardwareAssessment {
    let cpu_status = assess_cpu(cpu);
    let gpu_status = assess_gpu(gpu);
    let gpu_capability_status = assess_gpu_capabilities(gpu);
    let driver_status = assess_driver(gpu);
    let firmware_status = assess_firmware();
    let memory_status = assess_memory(memory);
    let storage_status = assess_storage_health(storage, storage_diagnostics);
    let network_status = assess_network(network);

    let performance_power_status = assess_performance_power(cpu, gpu, storage);
    let recommendations = build_recommendations(cpu, &driver_status, &firmware_status, storage);

    let overall_status = aggregate_health(&[
        &cpu_status,
        &gpu_status,
        &driver_status,
        &memory_status,
        &storage_status,
        &network_status,
    ])
    .to_string();

    HardwareAssessment {
        cpu_status,
        gpu_status,
        gpu_capability_status,
        driver_status,
        firmware_status,
        memory_status,
        storage_status,
        network_status,
        performance_power_status,
        recommendations,
        overall_status,
    }
}

fn assess_cpu(cpu: &CpuInfo) -> String {
    match cpu.temperature_c {
        Some(temp) if temp >= 90.0 => format!("warning: high CPU temperature ({temp:.0} C)"),
        Some(temp) if temp >= 80.0 => format!("attention: elevated CPU temperature ({temp:.0} C)"),
        Some(temp) => format!("ok: CPU temperature ({temp:.0} C)"),
        None => "unknown: CPU temperature unavailable".to_string(),
    }
}

fn assess_gpu(gpu: Option<&GpuInfo>) -> String {
    let Some(gpu) = gpu else {
        return "warning: GPU unavailable".to_string();
    };

    if let Some(temp) = gpu.temperature_c {
        if temp >= 90.0 {
            return format!("warning: high GPU temperature ({temp:.0} C)");
        }
        if temp >= 80.0 {
            return format!("attention: elevated GPU temperature ({temp:.0} C)");
        }
    }

    if gpu.driver.trim().is_empty() {
        return "attention: GPU detected without active driver".to_string();
    }

    match gpu.temperature_c {
        Some(temp) => format!("ok: GPU operational ({temp:.0} C)"),
        None => "ok: GPU detected".to_string(),
    }
}

fn assess_memory(memory: &MemoryInfo) -> String {
    let ram_pct = memory
        .used_gb
        .zip(memory.total_gb)
        .filter(|(_, total)| *total > 0.0)
        .map(|(used, total)| used / total * 100.0);

    let swap_pct = memory
        .swap_used_gb
        .zip(memory.swap_total_gb)
        .filter(|(_, total)| *total > 0.0)
        .map(|(used, total)| used / total * 100.0);

    match (ram_pct, swap_pct) {
        (Some(usage), _) if usage >= 95.0 => {
            format!("warning: critical memory usage ({usage:.1}%)")
        }
        (_, Some(swap)) if swap >= 95.0 => {
            format!("warning: critical swap pressure ({swap:.1}%)")
        }
        (Some(usage), _) if usage >= 85.0 => {
            format!("attention: high memory usage ({usage:.1}%)")
        }
        (_, Some(swap)) if swap >= 80.0 => {
            format!("attention: elevated swap pressure ({swap:.1}%)")
        }
        (Some(usage), _) => format!("ok: memory usage {usage:.1}%"),
        (None, _) => "unknown: memory usage unavailable".to_string(),
    }
}

fn assess_storage_health(
    storage: Option<&StorageInfo>,
    diagnostics: &StorageDiagnostics,
) -> String {
    let Some(storage) = storage else {
        return "warning: storage unavailable".to_string();
    };

    if diagnostics.health_status.starts_with("warning:") {
        return diagnostics.health_status.clone();
    }
    if storage.temperature_c.is_some_and(|temp| temp >= 70.0) {
        return "warning: high storage temperature".to_string();
    }
    if diagnostics.health_status.starts_with("attention:") {
        return diagnostics.health_status.clone();
    }
    if storage.firmware.is_none() {
        return "attention: storage firmware unavailable".to_string();
    }
    if diagnostics.health_status.starts_with("ok:") {
        return "ok: storage and SMART healthy".to_string();
    }
    "ok: storage detected".to_string()
}

fn assess_network(network: &NetworkInfo) -> String {
    let Some(iface) = network.interface.as_deref().filter(|s| !s.is_empty()) else {
        return "attention: no default network interface".to_string();
    };

    let operstate = network.operstate.as_deref().unwrap_or("unknown");
    if !is_interface_link_up(network.operstate.as_deref()) {
        return format!("warning: network interface {iface} is {operstate}");
    }

    if let Some(ping) = network.ping_ms
        && ping >= 200.0
    {
        return format!("attention: high network latency on {iface} ({ping:.0} ms)");
    }

    format!("ok: network interface {iface} up")
}

fn aggregate_health(statuses: &[&str]) -> &'static str {
    if statuses.iter().any(|s| s.starts_with("warning")) {
        "WARNING"
    } else if statuses.iter().any(|s| s.starts_with("unknown")) {
        "UNKNOWN"
    } else if statuses.iter().any(|s| s.starts_with("attention")) {
        "ATTENTION"
    } else {
        "OK"
    }
}

fn build_recommendations(
    cpu: &CpuInfo,
    driver_status: &str,
    firmware_status: &str,
    _storage: Option<&StorageInfo>,
) -> Vec<String> {
    let mut recommendations = Vec::new();

    if driver_status.starts_with("warning") {
        recommendations
            .push("Review the stale GPU driver profile before making driver changes.".to_string());
    }

    if firmware_status.contains("firmware update available") {
        recommendations.push(
            "Review the available SSD firmware update with fwupdmgr before applying it."
                .to_string(),
        );
    }

    if let Some(temp) = cpu.temperature_c {
        if temp >= 90.0 {
            recommendations.push(
                "Inspect CPU cooling and airflow before sustained high-load use.".to_string(),
            );
        } else if temp >= 80.0 {
            recommendations.push("Monitor CPU cooling under sustained load.".to_string());
        }
    }

    if recommendations.is_empty() {
        recommendations.push("No immediate configuration recommendations.".to_string());
    }

    recommendations
}

fn assess_firmware() -> String {
    let output = Command::new("fwupdmgr")
        .args(["get-devices", "--json"])
        .output();

    let output = match output {
        Ok(output) => output,
        Err(_) => return "unknown: fwupd device state unavailable".to_string(),
    };

    if !output.status.success() {
        return "unknown: fwupd device state unavailable".to_string();
    }

    let root: FwupdRoot = match serde_json::from_slice(&output.stdout) {
        Ok(root) => root,
        Err(_) => return "unknown: fwupd JSON unavailable".to_string(),
    };

    let updatable = root
        .devices
        .iter()
        .filter(|device| device.flags.iter().any(|flag| flag == "updatable"))
        .map(|device| device.name.as_deref().unwrap_or("unknown device"))
        .collect::<Vec<_>>();
    // "updatable" describes a capability, not the presence of a newer release.
    format!(
        "unknown: firmware updates not checked; {} updatable devices detected",
        updatable.len()
    )
}

fn assess_driver(gpu: Option<&GpuInfo>) -> String {
    let gpu = match gpu {
        Some(gpu) => gpu,
        None => return "warning: GPU unavailable".to_string(),
    };

    assess_active_driver(&gpu.vendor, &gpu.driver)
}

fn assess_active_driver(vendor: &str, driver: &str) -> String {
    let vendor = vendor.trim().trim_start_matches("0x").to_ascii_lowercase();
    let driver = driver.trim().to_ascii_lowercase();

    if driver.is_empty() {
        return "unknown: GPU driver unavailable".to_string();
    }

    let (vendor_name, expected_drivers): (&str, &[&str]) = match vendor.as_str() {
        "1002" => ("AMD", &["amdgpu", "radeon"]),
        "8086" => ("Intel", &["i915", "xe"]),
        "10de" => ("NVIDIA", &["nvidia", "nouveau"]),
        _ => return format!("unknown: unsupported GPU vendor {}", vendor),
    };

    if expected_drivers.contains(&driver.as_str()) {
        format!("ok: active driver {} matches {} GPU", driver, vendor_name)
    } else {
        format!(
            "warning: active driver {} is unexpected for {} GPU",
            driver, vendor_name
        )
    }
}

fn assess_gpu_capabilities(gpu: Option<&GpuInfo>) -> String {
    if gpu.is_none() {
        return "unknown: GPU unavailable".to_string();
    }

    "unknown: per-device graphics runtime unverified".to_string()
}

pub fn hardware_fingerprint(
    cpu: &CpuInfo,
    gpu: Option<&GpuInfo>,
    memory: &MemoryInfo,
    storage: Option<&StorageInfo>,
) -> String {
    let gpu_identity = gpu
        .map(|gpu| format!("{}:{}:{}", gpu.card, gpu.vendor, gpu.device))
        .unwrap_or_else(|| "none".to_string());

    let storage_identity = storage
        .map(|storage| format!("{}:{}", storage.model, storage.capacity_gb))
        .unwrap_or_else(|| "none".to_string());

    let identity = format!(
        "cpu:{}:{}:{}|gpu:{}|memory:{}|storage:{}",
        cpu.model,
        cpu.cores,
        cpu.threads,
        gpu_identity,
        memory
            .total_gb
            .map(|v| v.to_string())
            .unwrap_or_else(|| "unknown".to_string()),
        storage_identity
    );

    let digest = Sha256::digest(identity.as_bytes());
    format!("{:x}", digest)
}

pub fn inventory_fingerprint(
    cpu: &CpuInfo,
    gpus: &[GpuInfo],
    memory: &MemoryInfo,
    storage: Option<&StorageInfo>,
) -> String {
    let primary = hardware_fingerprint(cpu, gpus.first(), memory, storage);
    if gpus.len() <= 1 {
        return primary;
    }
    let mut identities: Vec<_> = gpus
        .iter()
        .map(|gpu| {
            format!(
                "{}:{}:{}:{}:{}",
                gpu.card, gpu.vendor, gpu.device, gpu.subsystem_vendor, gpu.subsystem_device
            )
        })
        .collect();
    identities.sort();
    format!(
        "{:x}",
        Sha256::digest(format!("{primary}|gpus:{}", identities.join("|")))
    )
}

pub fn assess_hardware_change(current_fingerprint: &str) -> String {
    let path = std::env::var_os("STATE_DIRECTORY")
        .map(std::path::PathBuf::from)
        .or_else(|| {
            std::env::var_os("XDG_STATE_HOME")
                .map(|p| std::path::PathBuf::from(p).join("zethropol"))
        })
        .or_else(|| {
            std::env::var_os("HOME")
                .map(|p| std::path::PathBuf::from(p).join(".local/state/zethropol"))
        })
        .map(|p| p.join("hardware-fingerprint"));
    let Some(path) = path else {
        return "unknown: no hardware baseline".to_string();
    };

    let previous = match std::fs::read_to_string(path) {
        Ok(value) => value.trim().to_string(),
        Err(_) => return "unknown: no hardware baseline".to_string(),
    };

    if previous == current_fingerprint {
        "ok: hardware unchanged".to_string()
    } else {
        "attention: hardware configuration changed".to_string()
    }
}

fn assess_performance_power(
    cpu: &CpuInfo,
    gpu: Option<&GpuInfo>,
    storage: Option<&StorageInfo>,
) -> String {
    let mut capabilities = Vec::new();

    match cpu.frequency_ghz {
        Some(freq) => capabilities.push(format!("CPU frequency {:.1} GHz", freq)),
        None => capabilities.push("CPU frequency unavailable".to_string()),
    }

    if let (Some(min), Some(max)) = (cpu.frequency_min_ghz, cpu.frequency_max_ghz) {
        capabilities.push(format!("CPU range {:.1}-{:.1} GHz", min, max));
    }

    if let Some(governor) = &cpu.governor {
        capabilities.push(format!("CPU governor {}", governor));
    }

    if cpu.threads >= 12 {
        capabilities.push("high thread capacity".to_string());
    } else if cpu.threads >= 8 {
        capabilities.push("multi-thread capacity".to_string());
    }

    if gpu.is_some() {
        capabilities.push("GPU detected; acceleration unverified".to_string());
    }

    if let Some(gpu) = gpu {
        if let Some(total) = gpu.vram_total_gb {
            if total > 0.0 {
                capabilities.push(format!("GPU VRAM {:.1} GiB", total));
            }
        }
    }

    if storage.is_some() {
        capabilities.push("storage detected; power management unverified".to_string());
    }

    if capabilities.is_empty() {
        "unknown: performance and power capabilities unavailable".to_string()
    } else {
        format!("ok: {}", capabilities.join("; "))
    }
}

#[cfg(test)]
mod driver_assessment_tests {
    use super::assess_active_driver;

    #[test]
    fn unknown_health_is_not_reported_as_ok() {
        assert_eq!(
            super::aggregate_health(&["ok: memory", "unknown: CPU sensor"]),
            "UNKNOWN"
        );
        assert_eq!(
            super::aggregate_health(&["unknown: CPU sensor", "warning: storage"]),
            "WARNING"
        );
        assert!(assess_active_driver("1002", "").starts_with("unknown:"));
    }
    #[test]
    fn amd_accepts_amdgpu_with_normalized_vendor_id() {
        assert!(assess_active_driver("0x1002", "amdgpu").starts_with("ok:"));
    }

    #[test]
    fn amd_accepts_legacy_radeon_driver() {
        assert!(assess_active_driver("1002", "radeon").starts_with("ok:"));
    }

    #[test]
    fn nvidia_accepts_nouveau_driver() {
        assert!(assess_active_driver("10de", "nouveau").starts_with("ok:"));
    }

    #[test]
    fn intel_accepts_xe_driver() {
        assert!(assess_active_driver("8086", "xe").starts_with("ok:"));
    }

    #[test]
    fn amd_rejects_nouveau_as_active_driver() {
        assert!(assess_active_driver("1002", "nouveau").starts_with("warning:"));
    }

    #[test]
    fn unified_health_evaluates_gpu_memory_storage_and_network() {
        use super::*;
        let gpu_hot = GpuInfo {
            card: "card0".to_string(),
            vendor: "0x1002".to_string(),
            device: "0x744c".to_string(),
            subsystem_vendor: "0x1002".to_string(),
            subsystem_device: "0x0e3a".to_string(),
            model: "RX".to_string(),
            family: "RDNA".to_string(),
            driver: "amdgpu".to_string(),
            usage_percent: None,
            memory_usage_percent: None,
            vram_used_gb: None,
            vram_total_gb: Some(16.0),
            temperature_c: Some(92.0),
            core_clock_mhz: None,
            memory_clock_mhz: None,
        };
        assert!(assess_gpu(Some(&gpu_hot)).starts_with("warning: high GPU temperature"));

        let swap_pressure = MemoryInfo {
            total_gb: Some(16.0),
            used_gb: Some(8.0),
            available_gb: Some(8.0),
            swap_total_gb: Some(8.0),
            swap_used_gb: Some(7.0),
        };
        assert!(assess_memory(&swap_pressure).starts_with("attention: elevated swap pressure"));

        let storage = StorageInfo {
            device_path: "/dev/nvme0n1".to_string(),
            model: "NVMe".to_string(),
            firmware: Some("1.0".to_string()),
            capacity_gb: 1000.0,
            used_gb: Some(200.0),
            available_gb: Some(800.0),
            temperature_c: Some(38.0),
        };
        let smart_warn = StorageDiagnostics {
            health_status: "warning: NVMe media/data integrity errors (1)".to_string(),
            temperature_c: Some(38.0),
            percentage_used: Some(5.0),
            available_spare_percent: Some(100.0),
            media_data_integrity_errors: Some(1),
            unsafe_shutdowns: Some(0),
            error_log_entries: Some(1),
            unsafe_shutdowns_status: "ok".to_string(),
            error_log_status: "warning".to_string(),
            self_test_status: "ok".to_string(),
        };
        assert!(
            assess_storage_health(Some(&storage), &smart_warn)
                .starts_with("warning: NVMe media/data integrity errors")
        );

        let net_down = NetworkInfo {
            interface: Some("eth0".to_string()),
            operstate: Some("down".to_string()),
            download_mbps: None,
            upload_mbps: None,
            ping_ms: None,
        };
        assert!(assess_network(&net_down).starts_with("warning: network interface eth0 is down"));

        let net_up = NetworkInfo {
            interface: Some("eth0".to_string()),
            operstate: Some("up".to_string()),
            download_mbps: Some(10.0),
            upload_mbps: Some(5.0),
            ping_ms: None,
        };
        assert!(assess_network(&net_up).starts_with("ok: network interface eth0 up"));
    }
}
