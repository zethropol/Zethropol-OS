use serde_json::{Map, Value, json};
use std::collections::HashMap;
use std::time::{SystemTime, UNIX_EPOCH};
use zbus::zvariant::OwnedValue;

pub struct DiagnosticsService;

fn operation_id() -> String {
    let timestamp = SystemTime::now()
        .duration_since(UNIX_EPOCH)
        .map(|value| value.as_millis())
        .unwrap_or_default();

    format!("diagnostics-{timestamp}")
}

fn extract_string_map(value: &OwnedValue) -> Option<HashMap<String, String>> {
    let dict = HashMap::<String, OwnedValue>::try_from(value.try_clone().ok()?).ok()?;
    let mut out = HashMap::new();
    for (k, v) in dict {
        if let Ok(s) = String::try_from(v) {
            out.insert(k, s);
        }
    }
    Some(out)
}

pub(crate) fn extract_hardware_health(state: &HashMap<String, OwnedValue>) -> Value {
    let health_map = state
        .get("data")
        .and_then(|data| HashMap::<String, OwnedValue>::try_from(data.try_clone().ok()?).ok())
        .and_then(|data| data.get("health").and_then(extract_string_map))
        .or_else(|| state.get("health").and_then(extract_string_map));

    match health_map {
        Some(map) if !map.is_empty() => {
            let mut obj = Map::new();
            obj.insert("available".to_string(), Value::Bool(true));
            for key in [
                "overall_status",
                "cpu_status",
                "gpu_status",
                "driver_status",
                "memory_status",
                "storage_status",
                "network_status",
            ] {
                if let Some(val) = map.get(key) {
                    obj.insert(key.to_string(), Value::String(val.clone()));
                }
            }
            Value::Object(obj)
        }
        _ => json!({
            "available": false,
            "overall_status": "UNKNOWN"
        }),
    }
}

async fn inspect_service(
    connection: &zbus::Connection,
    service_name: &str,
    object_path: &str,
    interface_name: &str,
) -> (Value, Option<HashMap<String, OwnedValue>>) {
    let result: Result<HashMap<String, OwnedValue>, String> = async {
        let proxy = zbus::Proxy::new(connection, service_name, object_path, interface_name)
            .await
            .map_err(|error| error.to_string())?;

        proxy
            .call("GetState", &())
            .await
            .map_err(|error| error.to_string())
    }
    .await;

    match result {
        Ok(state) => {
            let mut fields: Vec<String> = state.keys().cloned().collect();
            fields.sort();

            (
                json!({
                    "service": service_name,
                    "reachable": true,
                    "stateAvailable": true,
                    "fields": fields
                }),
                Some(state),
            )
        }
        Err(error) => (
            json!({
                "service": service_name,
                "reachable": false,
                "stateAvailable": false,
                "fields": [],
                "error": error
            }),
            None,
        ),
    }
}

#[zbus::interface(name = "org.zethropol.Diagnostics.v1")]
impl DiagnosticsService {
    async fn get_report(&self) -> String {
        let id = operation_id();

        let report = match zbus::Connection::system().await {
            Ok(connection) => {
                let (hardware, hardware_state) = inspect_service(
                    &connection,
                    "org.zethropol.Hardware",
                    "/org/zethropol/Hardware",
                    "org.zethropol.Hardware.v1",
                )
                .await;

                let (monitoring, _) = inspect_service(
                    &connection,
                    "org.zethropol.Monitoring",
                    "/org/zethropol/Monitoring",
                    "org.zethropol.Monitoring.v1",
                )
                .await;

                let health = hardware_state
                    .as_ref()
                    .map(extract_hardware_health)
                    .unwrap_or_else(|| {
                        json!({
                            "available": false,
                            "overall_status": "UNKNOWN"
                        })
                    });

                json!({
                    "success": true,
                    "code": "report_generated",
                    "message": "Tanılama raporu oluşturuldu.",
                    "operationId": id,
                    "data": {
                        "diagnosticType": "service_health",
                        "health": health,
                        "checks": {
                            "hardware": hardware,
                            "monitoring": monitoring
                        }
                    }
                })
            }
            Err(error) => json!({
                "success": false,
                "code": "system_bus_unavailable",
                "message": "Sistem D-Bus bağlantısı kurulamadı.",
                "operationId": id,
                "data": {
                    "error": error.to_string()
                }
            }),
        };

        report.to_string()
    }
}

#[cfg(test)]
mod tests {
    use super::{extract_hardware_health, operation_id};
    use std::collections::HashMap;
    use zbus::zvariant::{OwnedValue, Str};

    #[test]
    fn operation_id_uses_diagnostics_prefix() {
        let id = operation_id();
        assert!(id.starts_with("diagnostics-"));
        assert!(id.len() > "diagnostics-".len());
    }

    #[test]
    fn operation_ids_are_generated_for_each_operation() {
        let first = operation_id();
        let second = operation_id();
        assert!(first.starts_with("diagnostics-"));
        assert!(second.starts_with("diagnostics-"));
    }

    #[test]
    fn extracts_unified_health_from_hardware_envelope() {
        let mut health = HashMap::new();
        health.insert(
            "overall_status".to_string(),
            OwnedValue::from(Str::from("OK")),
        );
        health.insert(
            "cpu_status".to_string(),
            OwnedValue::from(Str::from("ok: CPU temperature (45 C)")),
        );
        health.insert(
            "gpu_status".to_string(),
            OwnedValue::from(Str::from("ok: GPU operational (42 C)")),
        );
        health.insert(
            "driver_status".to_string(),
            OwnedValue::from(Str::from("ok: active driver amdgpu matches AMD GPU")),
        );
        health.insert(
            "memory_status".to_string(),
            OwnedValue::from(Str::from("ok: memory usage 40.0%")),
        );
        health.insert(
            "storage_status".to_string(),
            OwnedValue::from(Str::from("ok: storage and SMART healthy")),
        );
        health.insert(
            "network_status".to_string(),
            OwnedValue::from(Str::from("ok: network interface eth0 up")),
        );

        let mut data = HashMap::new();
        data.insert("health".to_string(), OwnedValue::from(health));

        let mut envelope = HashMap::new();
        envelope.insert("data".to_string(), OwnedValue::from(data));

        let extracted = extract_hardware_health(&envelope);
        assert_eq!(extracted["available"], true);
        assert_eq!(extracted["overall_status"], "OK");
        assert_eq!(extracted["network_status"], "ok: network interface eth0 up");
        assert_eq!(extracted["storage_status"], "ok: storage and SMART healthy");
    }

    #[test]
    fn missing_health_returns_unknown_fallback() {
        let empty = HashMap::new();
        let extracted = extract_hardware_health(&empty);
        assert_eq!(extracted["available"], false);
        assert_eq!(extracted["overall_status"], "UNKNOWN");
    }
}
