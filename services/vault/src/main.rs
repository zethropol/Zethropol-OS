mod backup_recovery;
mod core_lifecycle;
mod integrity;
mod keys;
mod models;
mod runtime_access;
mod storage;
mod vault_service;

#[cfg(test)]
mod tests;

use crate::storage::{VaultConfig, VaultManager, VirtualLoopbackDriver};
use crate::vault_service::{PolkitAuthorizer, VaultService};
use std::future::pending;
use std::sync::Arc;
use zbus::connection::Builder;

#[tokio::main]
async fn main() -> Result<(), Box<dyn std::error::Error>> {
    let config = VaultConfig::default();
    let driver = Box::new(VirtualLoopbackDriver::default());
    let manager = VaultManager::new(config, driver);
    let service = VaultService::new(manager, Arc::new(PolkitAuthorizer));

    let _conn = Builder::system()?
        .name("org.zethropol.Vault")?
        .serve_at("/org/zethropol/Vault", service)?
        .build()
        .await?;

    eprintln!("zethropol-vault service started on org.zethropol.Vault");
    pending::<()>().await;
    Ok(())
}
