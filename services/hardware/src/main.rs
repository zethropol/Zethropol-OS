mod dbus;
mod hardware;
use hardware::network::NetworkInfo;
use hardware::power::PowerInfo;

use hardware::cpu::CpuInfo;
use hardware::diagnostics::assess_storage;
use hardware::gpu::GpuInfo;
use hardware::intelligence::{assess, assess_hardware_change, hardware_fingerprint};
use hardware::memory::MemoryInfo;
use hardware::state::NormalizedHardwareState;
use hardware::storage::StorageInfo;
use std::io::{self, Write};

struct HardwareInfo {
    cpu: CpuInfo,
    gpu: Option<GpuInfo>,
    memory: MemoryInfo,
    storage: Option<StorageInfo>,
    network: NetworkInfo,
}

fn main() {
    if std::env::args().any(|arg| arg == "--dbus-service") {
        run_dbus_service();
        return;
    }
    if std::env::args().any(|arg| arg == "--intelligence") {
        print_intelligence();
        return;
    }

    if std::env::args().any(|arg| arg == "--json") {
        print_json();
        return;
    }

    if std::env::args().any(|arg| arg == "--monitor-json") {
        print_monitor_json();
        return;
    }

    if std::env::args().any(|arg| arg == "--monitor") {
        print_monitor_data();
        return;
    }

    let hardware = HardwareInfo {
        cpu: hardware::cpu::read(),
        gpu: hardware::gpu::read(),
        memory: hardware::memory::read(),
        storage: hardware::storage::read(),
        network: hardware::network::read(),
    };

    println!("Zethropol Hardware Service");
    println!("CPU: {}", hardware.cpu.model);
    println!("Cores: {}", hardware.cpu.cores);
    println!("Threads: {}", hardware.cpu.threads);
    println!("CPU Usage: {}%", measurement(hardware.cpu.usage_percent, 1));

    match hardware.cpu.temperature_c {
        Some(value) => println!("CPU Temperature: {value:.1} °C"),
        None => println!("CPU Temperature: Unavailable"),
    }

    match hardware.cpu.frequency_ghz {
        Some(ghz) => println!("Frequency: {ghz:.2} GHz"),
        None => println!("Frequency: Unavailable"),
    }

    match hardware.gpu {
        Some(gpu) => {
            println!("GPU: {}", gpu.card);
            println!("GPU Vendor: {}", gpu.vendor);
            println!("GPU Device: {}", gpu.device);
            println!("GPU Driver: {}", gpu.driver);

            match gpu.usage_percent {
                Some(value) => println!("GPU Load: {value:.0}%"),
                None => println!("GPU Load: Unavailable"),
            }

            match gpu.memory_usage_percent {
                Some(value) => println!("GPU Memory Load: {value:.0}%"),
                None => println!("GPU Memory Load: Unavailable"),
            }

            match gpu.core_clock_mhz {
                Some(value) => println!("GPU Core Clock: {value:.0} MHz"),
                None => println!("GPU Core Clock: Unavailable"),
            }

            match gpu.memory_clock_mhz {
                Some(value) => println!("GPU Memory Clock: {value:.0} MHz"),
                None => println!("GPU Memory Clock: Unavailable"),
            }

            match (gpu.vram_used_gb, gpu.vram_total_gb) {
                (Some(used), Some(total)) => {
                    println!("VRAM: {used:.2} / {total:.2} GB");
                }
                _ => println!("VRAM: Unavailable"),
            }

            match gpu.temperature_c {
                Some(value) => println!("GPU Temperature: {value:.1} °C"),
                None => println!("GPU Temperature: Unavailable"),
            }
        }
        None => println!("GPU: Unavailable"),
    }

    match hardware.storage {
        Some(storage) => {
            println!("Storage: {}", storage.model);
            println!(
                "Storage Firmware: {}",
                storage.firmware.as_deref().unwrap_or("Unavailable")
            );
            println!("Storage Capacity: {:.0} GB", storage.capacity_gb);
            println!("Storage Used: {} GB", measurement(storage.used_gb, 2));
            println!(
                "Storage Available: {} GB",
                measurement(storage.available_gb, 2)
            );

            match storage.temperature_c {
                Some(value) => println!("Storage Temperature: {value:.1} °C"),
                None => println!("Storage Temperature: Unavailable"),
            }
        }
        None => println!("Storage: Unavailable"),
    }

    println!(
        "Network Download: {} Mbps",
        measurement(hardware.network.download_mbps, 2)
    );
    println!(
        "Network Upload: {} Mbps",
        measurement(hardware.network.upload_mbps, 2)
    );
    match hardware.network.ping_ms {
        Some(value) => println!("Network Ping: {value:.1} ms"),
        None => println!("Network Ping: Unavailable"),
    }
    fn print_intelligence() {
        let hardware = HardwareInfo {
            cpu: hardware::cpu::read(),
            gpu: hardware::gpu::read(),
            memory: hardware::memory::read(),
            storage: hardware::storage::read(),
            network: hardware::network::read(),
        };

        let storage_diagnostics = assess_storage(hardware.storage.as_ref());
        let assessment = assess(
            &hardware.cpu,
            hardware.gpu.as_ref(),
            &hardware.memory,
            hardware.storage.as_ref(),
            &hardware.network,
            &storage_diagnostics,
        );

        let fingerprint = hardware_fingerprint(
            &hardware.cpu,
            hardware.gpu.as_ref(),
            &hardware.memory,
            hardware.storage.as_ref(),
        );
        let hardware_change_status = assess_hardware_change(&fingerprint);
        let power = PowerInfo::read();
        let system = hardware::system::read();
        let normalized_state = NormalizedHardwareState::from_assessment(
            &hardware.cpu,
            &hardware.memory,
            &assessment,
            hardware.gpu.as_ref(),
            hardware.storage.as_ref(),
            &hardware.network,
            &storage_diagnostics,
            &power,
            hardware_change_status.clone(),
            &system,
        );

        println!("Zethropol Hardware Intelligence");
        println!("Hardware Fingerprint: {}", fingerprint);
        println!("Hardware Change: {}", hardware_change_status);
        println!(
            "Normalized CPU: model={}, cores={}, threads={}, frequency={:?} GHz, range={:?}-{:?} GHz, governor={:?}, temperature={:?} °C, usage={:?}%",
            normalized_state.cpu.model,
            normalized_state.cpu.cores,
            normalized_state.cpu.threads,
            normalized_state.cpu.frequency_ghz,
            normalized_state.cpu.frequency_min_ghz,
            normalized_state.cpu.frequency_max_ghz,
            normalized_state.cpu.governor,
            normalized_state.cpu.temperature_c,
            normalized_state.cpu.usage_percent
        );
        println!(
            "Normalized GPU: detected={}, card={:?}, vendor={:?}, device={:?}, driver={:?}, capability={}",
            normalized_state.gpu.detected,
            normalized_state.gpu.card,
            normalized_state.gpu.vendor,
            normalized_state.gpu.device,
            normalized_state.gpu.driver,
            normalized_state.gpu.capability_status
        );
        println!(
            "Normalized Storage: detected={}, device={:?}, model={:?}, firmware={:?}, capacity={:?} GB, used={:?} GB, available={:?} GB, temperature={:?} °C",
            normalized_state.normalized_storage.detected,
            normalized_state.normalized_storage.device_path,
            normalized_state.normalized_storage.model,
            normalized_state.normalized_storage.firmware,
            normalized_state.normalized_storage.capacity_gb,
            normalized_state.normalized_storage.used_gb,
            normalized_state.normalized_storage.available_gb,
            normalized_state.normalized_storage.temperature_c
        );
        println!(
            "Normalized Memory: total={:?} GB, used={:?} GB, available={:?} GB",
            normalized_state.memory.total_gb,
            normalized_state.memory.used_gb,
            normalized_state.memory.available_gb
        );
        println!("Normalized Storage: {}", normalized_state.storage);
        println!(
            "Normalized Network: download={:?} Mbps, upload={:?} Mbps, ping={:?} ms",
            normalized_state.network.download_mbps,
            normalized_state.network.upload_mbps,
            normalized_state.network.ping_ms
        );
        println!(
            "Normalized Firmware: status={}, update_available={}, capsule_updates_available={}",
            normalized_state.firmware.status,
            normalized_state.firmware.update_available,
            normalized_state.firmware.capsule_updates_available
        );
        println!(
            "Normalized Capabilities: cpu_frequency={:?} GHz, cpu_range={:?}-{:?} GHz, governor={:?}, thread_capacity={}, gpu_acceleration={:?}, gpu_vram={:?} GiB, storage_power_management={:?}",
            normalized_state.capabilities.cpu_frequency_ghz,
            normalized_state.capabilities.cpu_frequency_min_ghz,
            normalized_state.capabilities.cpu_frequency_max_ghz,
            normalized_state.capabilities.cpu_governor,
            normalized_state.capabilities.thread_capacity,
            normalized_state.capabilities.gpu_acceleration,
            normalized_state.capabilities.gpu_vram_gb,
            normalized_state.capabilities.storage_power_management
        );
        println!(
            "Normalized Health: overall={}, cpu={}, gpu={}, driver={}, memory={}, storage={}",
            normalized_state.health.overall_status,
            normalized_state.health.cpu_status,
            normalized_state.health.gpu_status,
            normalized_state.health.driver_status,
            normalized_state.health.memory_status,
            normalized_state.health.storage_status
        );
        println!(
            "Normalized Changes: status={}, changed={}, message={}",
            normalized_state.changes.status,
            normalized_state.changes.changed,
            normalized_state.changes.message
        );
        println!("Overall: {}", assessment.overall_status);
        println!("CPU: {}", assessment.cpu_status);
        println!("GPU: {}", assessment.gpu_status);
        println!("GPU Capability: {}", assessment.gpu_capability_status);
        println!("Driver: {}", assessment.driver_status);
        println!("Firmware: {}", assessment.firmware_status);
        println!("Memory: {}", assessment.memory_status);
        println!("Storage: {}", assessment.storage_status);
        println!("Storage Health: {}", storage_diagnostics.health_status);
        match storage_diagnostics.temperature_c {
            Some(value) => println!("Storage Diagnostic Temperature: {value:.1} °C"),
            None => println!("Storage Diagnostic Temperature: Unavailable"),
        }
        match storage_diagnostics.percentage_used {
            Some(value) => println!("Storage Wear: {value:.0}%"),
            None => println!("Storage Wear: Unavailable"),
        }
        match storage_diagnostics.available_spare_percent {
            Some(value) => println!("Storage Spare: {value:.0}%"),
            None => println!("Storage Spare: Unavailable"),
        }
        match storage_diagnostics.media_data_integrity_errors {
            Some(value) => println!("Storage Media Errors: {value}"),
            None => println!("Storage Media Errors: Unavailable"),
        }
        match storage_diagnostics.unsafe_shutdowns {
            Some(value) => println!("Storage Unsafe Shutdowns: {value}"),
            None => println!("Storage Unsafe Shutdowns: Unavailable"),
        }
        match storage_diagnostics.error_log_entries {
            Some(value) => println!("Storage Error Log Entries: {value}"),
            None => println!("Storage Error Log Entries: Unavailable"),
        }
        println!(
            "Storage Unsafe Shutdowns Status: {}",
            storage_diagnostics.unsafe_shutdowns_status
        );
        println!(
            "Storage Error Log Status: {}",
            storage_diagnostics.error_log_status
        );
        println!(
            "Storage Self-Test: {}",
            storage_diagnostics.self_test_status
        );
        println!(
            "Performance / Power: {}",
            assessment.performance_power_status
        );
        for recommendation in &assessment.recommendations {
            println!("Recommendation: {}", recommendation);
        }
    }

    println!("RAM Total: {} GB", measurement(hardware.memory.total_gb, 2));
    println!("RAM Used: {} GB", measurement(hardware.memory.used_gb, 2));
    println!(
        "RAM Available: {} GB",
        measurement(hardware.memory.available_gb, 2)
    );
}

fn measurement(value: Option<f64>, precision: usize) -> String {
    value
        .map(|value| format!("{value:.precision$}"))
        .unwrap_or_else(|| "Unavailable".to_string())
}

fn print_json() {
    println!(
        "{}",
        serde_json::to_string_pretty(&dbus::collect_state()).unwrap()
    );
}

fn print_monitor_json() {
    let hardware = HardwareInfo {
        cpu: hardware::cpu::read(),
        gpu: hardware::gpu::read(),
        memory: hardware::memory::read(),
        storage: hardware::storage::read(),
        network: hardware::network::read(),
    };

    let gpu = hardware.gpu.as_ref();
    let storage = hardware.storage.as_ref();

    let state = serde_json::json!({
        "cpu_usage_percent": hardware.cpu.usage_percent,
        "cpu_temperature_c": hardware.cpu.temperature_c,
        "cpu_frequency_ghz": hardware.cpu.frequency_ghz,
        "gpu_usage_percent": gpu.and_then(|value| value.usage_percent),
        "gpu_memory_usage_percent": gpu.and_then(|value| value.memory_usage_percent),
        "gpu_core_clock_mhz": gpu.and_then(|value| value.core_clock_mhz),
        "gpu_vram_used_gb": gpu.and_then(|value| value.vram_used_gb),
        "gpu_vram_total_gb": gpu.and_then(|value| value.vram_total_gb),
        "gpu_temperature_c": gpu.and_then(|value| value.temperature_c),
        "gpu_memory_clock_mhz": gpu.and_then(|value| value.memory_clock_mhz),
        "memory_used_gb": hardware.memory.used_gb,
        "memory_total_gb": hardware.memory.total_gb,
        "storage_used_gb": storage.and_then(|value| value.used_gb),
        "storage_capacity_gb": storage.map(|value| value.capacity_gb),
        "storage_available_gb": storage.and_then(|value| value.available_gb),
        "storage_temperature_c": storage.and_then(|value| value.temperature_c),
        "network_download_mbps": hardware.network.download_mbps,
        "network_upload_mbps": hardware.network.upload_mbps,
        "network_ping_ms": hardware.network.ping_ms
    });

    println!("{}", serde_json::to_string(&state).unwrap());
    io::stdout().flush().ok();
}

fn print_monitor_data() {
    let hardware = HardwareInfo {
        cpu: hardware::cpu::read(),
        gpu: hardware::gpu::read(),
        memory: hardware::memory::read(),
        storage: hardware::storage::read(),
        network: hardware::network::read(),
    };

    let gpu = hardware.gpu.as_ref();
    let storage = hardware.storage.as_ref();

    println!(
        "{:.1} {:.1} {:.0} {:.1} {:.0} {:.0} {:.2} {:.2} {:.1} {:.0} {:.2} {:.2} {:.2} {:.2} {:.2} {:.1} {:.2} {:.2} {:.1}",
        hardware.cpu.usage_percent.unwrap_or(0.0),
        hardware.cpu.temperature_c.unwrap_or(0.0),
        hardware.cpu.frequency_ghz.unwrap_or(0.0) * 1000.0,
        gpu.and_then(|value| value.usage_percent).unwrap_or(0.0),
        gpu.and_then(|value| value.memory_usage_percent)
            .unwrap_or(0.0),
        gpu.and_then(|value| value.core_clock_mhz).unwrap_or(0.0),
        gpu.and_then(|value| value.vram_used_gb).unwrap_or(0.0),
        gpu.and_then(|value| value.vram_total_gb).unwrap_or(0.0),
        gpu.and_then(|value| value.temperature_c).unwrap_or(0.0),
        gpu.and_then(|value| value.memory_clock_mhz).unwrap_or(0.0),
        hardware.memory.used_gb.unwrap_or(0.0),
        hardware.memory.total_gb.unwrap_or(0.0),
        storage.and_then(|value| value.used_gb).unwrap_or(0.0),
        storage.map(|value| value.capacity_gb).unwrap_or(0.0),
        storage.and_then(|value| value.available_gb).unwrap_or(0.0),
        storage.and_then(|value| value.temperature_c).unwrap_or(0.0),
        hardware.network.download_mbps.unwrap_or(0.0) / 8.388608,
        hardware.network.upload_mbps.unwrap_or(0.0) / 8.388608,
        hardware.network.ping_ms.unwrap_or(0.0),
    );
    io::stdout().flush().ok();
}

fn run_dbus_service() {
    let runtime = tokio::runtime::Runtime::new().expect("failed to create Tokio runtime");

    runtime.block_on(async {
        let service = dbus::HardwareService::new();

        let connection = zbus::connection::Builder::system()
            .expect("failed to connect to system D-Bus")
            .name("org.zethropol.Hardware")
            .expect("failed to acquire D-Bus service name")
            .serve_at("/org/zethropol/Hardware", service)
            .expect("failed to register Hardware service")
            .build()
            .await
            .expect("failed to build Hardware D-Bus service connection");

        connection.closed().await;
        eprintln!("Hardware D-Bus connection closed; exiting for service manager recovery.");
        std::process::exit(1);
    });
}
