package org.zethropol.agent.security

import org.zethropol.agent.core.AgentResult

/**
 * Platform-independent persistent P-256 device identity key store contract.
 * Android application modules will provide the AndroidKeyStore implementation in Stage 2.2+.
 * Private key material is NEVER exported through this interface.
 */
interface IdentityKeyStore {
    fun ensureKeyPair(alias: String): AgentResult<ByteArray>
    fun getPublicKeySpkiDer(alias: String): AgentResult<ByteArray>
    fun signSha256Ecdsa(alias: String, rawMessage: ByteArray): AgentResult<ByteArray>
    fun deleteKeyPair(alias: String): AgentResult<Unit>
}
