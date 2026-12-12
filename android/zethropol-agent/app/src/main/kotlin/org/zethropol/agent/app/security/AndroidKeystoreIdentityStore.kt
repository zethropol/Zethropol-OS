package org.zethropol.agent.app.security

import android.security.keystore.KeyGenParameterSpec
import android.security.keystore.KeyProperties
import org.zethropol.agent.core.AgentError
import org.zethropol.agent.core.AgentErrorCode
import org.zethropol.agent.core.AgentResult
import org.zethropol.agent.security.IdentityKeyStore
import java.security.KeyPairGenerator
import java.security.KeyStore
import java.security.Signature
import java.security.spec.ECGenParameterSpec

/**
 * Hardware-backed AndroidKeyStore implementation of IdentityKeyStore (API 29+).
 * Private P-256 key never leaves AndroidKeyStore (StrongBox with TEE fallback).
 */
class AndroidKeystoreIdentityStore : IdentityKeyStore {
    private fun loadKeyStore(): KeyStore =
        KeyStore.getInstance(ANDROID_KEYSTORE).apply { load(null) }

    override fun ensureKeyPair(alias: String): AgentResult<ByteArray> {
        return try {
            val ks = loadKeyStore()
            if (!ks.containsAlias(alias)) {
                generateKeyPair(alias, preferStrongBox = true)
            }
            getPublicKeySpkiDer(alias)
        } catch (e: Exception) {
            AgentResult.Failure(AgentError(AgentErrorCode.CRYPTO_ERROR, "AndroidKeyStore key generation failed: ${e.message}"))
        }
    }

    private fun generateKeyPair(alias: String, preferStrongBox: Boolean) {
        val kpg = KeyPairGenerator.getInstance(KeyProperties.KEY_ALGORITHM_EC, ANDROID_KEYSTORE)
        val builder = KeyGenParameterSpec.Builder(alias, KeyProperties.PURPOSE_SIGN)
            .setAlgorithmParameterSpec(ECGenParameterSpec("secp256r1"))
            .setDigests(KeyProperties.DIGEST_SHA256)
        if (preferStrongBox) {
            try {
                builder.setIsStrongBoxBacked(true)
                kpg.initialize(builder.build())
                kpg.generateKeyPair()
                return
            } catch (_: Exception) {
                // Fallback to TEE when StrongBox is unavailable on the device
            }
        }
        builder.setIsStrongBoxBacked(false)
        kpg.initialize(builder.build())
        kpg.generateKeyPair()
    }

    override fun getPublicKeySpkiDer(alias: String): AgentResult<ByteArray> {
        return try {
            val ks = loadKeyStore()
            val cert = ks.getCertificate(alias)
                ?: return AgentResult.Failure(AgentError(AgentErrorCode.INVALID_STATE, "Key alias not found: $alias"))
            val spki = cert.publicKey.encoded
            val check = org.zethropol.agent.security.AgentCrypto.loadP256PublicKeyFromSpki(spki)
            if (check.isFailure) {
                return AgentResult.Failure(check.errorOrNull()!!)
            }
            AgentResult.Success(spki)
        } catch (e: Exception) {
            AgentResult.Failure(AgentError(AgentErrorCode.CRYPTO_ERROR, "Failed to read SPKI DER: ${e.message}"))
        }
    }

    override fun signSha256Ecdsa(alias: String, rawMessage: ByteArray): AgentResult<ByteArray> {
        return try {
            val ks = loadKeyStore()
            val entry = ks.getEntry(alias, null) as? KeyStore.PrivateKeyEntry
                ?: return AgentResult.Failure(AgentError(AgentErrorCode.INVALID_STATE, "PrivateKeyEntry missing: $alias"))
            val sig = Signature.getInstance("SHA256withECDSA").apply {
                initSign(entry.privateKey)
                update(rawMessage)
            }.sign()
            AgentResult.Success(sig)
        } catch (e: Exception) {
            AgentResult.Failure(AgentError(AgentErrorCode.CRYPTO_ERROR, "AndroidKeyStore sign failed: ${e.message}"))
        }
    }

    override fun deleteKeyPair(alias: String): AgentResult<Unit> {
        return try {
            val ks = loadKeyStore()
            if (ks.containsAlias(alias)) {
                ks.deleteEntry(alias)
            }
            AgentResult.Success(Unit)
        } catch (e: Exception) {
            AgentResult.Failure(AgentError(AgentErrorCode.CRYPTO_ERROR, "Failed to delete key: ${e.message}"))
        }
    }

    companion object {
        private const val ANDROID_KEYSTORE = "AndroidKeyStore"
    }
}
