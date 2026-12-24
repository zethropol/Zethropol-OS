use serde::{Deserialize, Serialize};
use std::fs;
use std::path::Path;

/// Pure-Rust FIPS 180-4 SHA-256 implementation (offline, zero external crypto crate dependency).
pub fn sha256_bytes(data: &[u8]) -> [u8; 32] {
    const K: [u32; 64] = [
        0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4,
        0xab1c5ed5, 0xd807aa98, 0x12835b01, 0x243185be, 0x550c7dc3, 0x72be5d74, 0x80deb1fe,
        0x9bdc06a7, 0xc19bf174, 0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc, 0x2de92c6f,
        0x4a7484aa, 0x5cb0a9dc, 0x76f988da, 0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7,
        0xc6e00bf3, 0xd5a79147, 0x06ca6351, 0x14292967, 0x27b70a85, 0x2e1b2138, 0x4d2c6dfc,
        0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85, 0xa2bfe8a1, 0xa81a664b,
        0xc24b8b70, 0xc76c51a3, 0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070, 0x19a4c116,
        0x1e376c08, 0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f, 0x682e6ff3,
        0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208, 0x90befffa, 0xa4506ceb, 0xbef9a3f7,
        0xc67178f2,
    ];

    let mut h: [u32; 8] = [
        0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a, 0x510e527f, 0x9b05688c, 0x1f83d9ab,
        0x5be0cd19,
    ];

    let bit_len = (data.len() as u64) * 8;
    let mut msg = data.to_vec();
    msg.push(0x80);
    while (msg.len() % 64) != 56 {
        msg.push(0);
    }
    msg.extend_from_slice(&bit_len.to_be_bytes());

    for chunk in msg.chunks_exact(64) {
        let mut w = [0u32; 64];
        for i in 0..16 {
            w[i] = u32::from_be_bytes([
                chunk[4 * i],
                chunk[4 * i + 1],
                chunk[4 * i + 2],
                chunk[4 * i + 3],
            ]);
        }
        for i in 16..64 {
            let s0 = w[i - 15].rotate_right(7) ^ w[i - 15].rotate_right(18) ^ (w[i - 15] >> 3);
            let s1 = w[i - 2].rotate_right(17) ^ w[i - 2].rotate_right(19) ^ (w[i - 2] >> 10);
            w[i] = w[i - 16]
                .wrapping_add(s0)
                .wrapping_add(w[i - 7])
                .wrapping_add(s1);
        }

        let [mut a, mut b, mut c, mut d, mut e, mut f, mut g, mut hh] = h;
        for i in 0..64 {
            let s1 = e.rotate_right(6) ^ e.rotate_right(11) ^ e.rotate_right(25);
            let ch = (e & f) ^ ((!e) & g);
            let temp1 = hh
                .wrapping_add(s1)
                .wrapping_add(ch)
                .wrapping_add(K[i])
                .wrapping_add(w[i]);
            let s0 = a.rotate_right(2) ^ a.rotate_right(13) ^ a.rotate_right(22);
            let maj = (a & b) ^ (a & c) ^ (b & c);
            let temp2 = s0.wrapping_add(maj);

            hh = g;
            g = f;
            f = e;
            e = d.wrapping_add(temp1);
            d = c;
            c = b;
            b = a;
            a = temp1.wrapping_add(temp2);
        }

        h[0] = h[0].wrapping_add(a);
        h[1] = h[1].wrapping_add(b);
        h[2] = h[2].wrapping_add(c);
        h[3] = h[3].wrapping_add(d);
        h[4] = h[4].wrapping_add(e);
        h[5] = h[5].wrapping_add(f);
        h[6] = h[6].wrapping_add(g);
        h[7] = h[7].wrapping_add(hh);
    }

    let mut out = [0u8; 32];
    for (i, word) in h.iter().enumerate() {
        out[4 * i..4 * i + 4].copy_from_slice(&word.to_be_bytes());
    }
    out
}

pub fn to_hex(bytes: &[u8]) -> String {
    let mut s = String::with_capacity(bytes.len() * 2);
    for b in bytes {
        use std::fmt::Write;
        let _ = write!(&mut s, "{b:02x}");
    }
    s
}

pub fn sha256_hex(data: &[u8]) -> String {
    to_hex(&sha256_bytes(data))
}

/// RFC 2104 HMAC-SHA256 used for V3 signed manifest verification (swappable with Ed25519 keyring).
pub fn hmac_sha256_hex(key: &[u8], message: &[u8]) -> String {
    let mut block_key = [0u8; 64];
    if key.len() > 64 {
        let digest = sha256_bytes(key);
        block_key[..32].copy_from_slice(&digest);
    } else {
        block_key[..key.len()].copy_from_slice(key);
    }

    let mut o_key_pad = [0x5cu8; 64];
    let mut i_key_pad = [0x36u8; 64];
    for i in 0..64 {
        o_key_pad[i] ^= block_key[i];
        i_key_pad[i] ^= block_key[i];
    }

    let mut inner = Vec::with_capacity(64 + message.len());
    inner.extend_from_slice(&i_key_pad);
    inner.extend_from_slice(message);
    let inner_hash = sha256_bytes(&inner);

    let mut outer = Vec::with_capacity(64 + 32);
    outer.extend_from_slice(&o_key_pad);
    outer.extend_from_slice(&inner_hash);
    to_hex(&sha256_bytes(&outer))
}

#[derive(Debug, Clone, Serialize, Deserialize)]
pub struct ManifestEntry {
    pub relative_path: String,
    pub sha256: String,
    pub size_bytes: u64,
}

#[derive(Debug, Clone, Serialize, Deserialize)]
pub struct CoreManifest {
    pub core_version: String,
    pub key_id: String,
    pub entries: Vec<ManifestEntry>,
    pub signature_hex: String,
}

impl CoreManifest {
    pub fn canonical_payload(&self) -> String {
        let mut lines = Vec::with_capacity(self.entries.len() + 2);
        lines.push(format!("version={}", self.core_version));
        lines.push(format!("key_id={}", self.key_id));
        for e in &self.entries {
            lines.push(format!(
                "file={}|size={}|sha256={}",
                e.relative_path, e.size_bytes, e.sha256
            ));
        }
        lines.join("\n")
    }

    #[cfg_attr(not(test), allow(dead_code))]
    pub fn sign_with_key(&mut self, signing_key: &[u8]) {
        let payload = self.canonical_payload();
        self.signature_hex = hmac_sha256_hex(signing_key, payload.as_bytes());
    }

    pub fn verify_signature(&self, trusted_key: &[u8]) -> bool {
        let expected = hmac_sha256_hex(trusted_key, self.canonical_payload().as_bytes());
        constant_time_eq(expected.as_bytes(), self.signature_hex.as_bytes())
    }
}

pub fn constant_time_eq(a: &[u8], b: &[u8]) -> bool {
    if a.len() != b.len() {
        return false;
    }
    let mut diff = 0u8;
    for (x, y) in a.iter().zip(b.iter()) {
        diff |= x ^ y;
    }
    diff == 0
}

#[derive(Debug, Clone, Serialize, Deserialize)]
pub struct IntegrityReport {
    pub ok: bool,
    pub core_version: String,
    pub signature_valid: bool,
    pub checked_files: usize,
    pub missing_files: Vec<String>,
    pub tampered_files: Vec<String>,
    pub message: String,
}

pub fn verify_core_directory(
    core_root: &Path,
    manifest: &CoreManifest,
    trusted_key: &[u8],
) -> IntegrityReport {
    let signature_valid = manifest.verify_signature(trusted_key);
    let mut missing_files = Vec::new();
    let mut tampered_files = Vec::new();

    for entry in &manifest.entries {
        if entry.relative_path.contains("..") || entry.relative_path.starts_with('/') {
            tampered_files.push(entry.relative_path.clone());
            continue;
        }
        let full_path = core_root.join(&entry.relative_path);
        match fs::read(&full_path) {
            Ok(bytes) => {
                let actual_size = bytes.len() as u64;
                let actual_hash = sha256_hex(&bytes);
                if actual_size != entry.size_bytes || actual_hash != entry.sha256 {
                    tampered_files.push(entry.relative_path.clone());
                }
            }
            Err(_) => {
                missing_files.push(entry.relative_path.clone());
            }
        }
    }

    let ok = signature_valid && missing_files.is_empty() && tampered_files.is_empty();
    let message = if ok {
        format!(
            "Core {} bütünlüğü ve imzası doğrulandı ({} dosya)",
            manifest.core_version,
            manifest.entries.len()
        )
    } else if !signature_valid {
        "Manifesto imzası doğrulanamadı".to_string()
    } else {
        format!(
            "Bütünlük ihlali: {} eksik, {} değiştirilmiş dosya",
            missing_files.len(),
            tampered_files.len()
        )
    };

    IntegrityReport {
        ok,
        core_version: manifest.core_version.clone(),
        signature_valid,
        checked_files: manifest.entries.len(),
        missing_files,
        tampered_files,
        message,
    }
}
