package org.zethropol.agent.core

enum class AgentErrorCode {
    INVALID_FORMAT,
    INVALID_LENGTH,
    INVALID_STATE,
    INVALID_HMAC,
    INVALID_SIGNATURE,
    COUNTER_OVERFLOW,
    COUNTER_REPLAY_OR_GAP,
    CRYPTO_ERROR
}

data class AgentError(
    val code: AgentErrorCode,
    val message: String
)

sealed interface AgentResult<out T> {
    data class Success<T>(val value: T) : AgentResult<T>
    data class Failure(val error: AgentError) : AgentResult<Nothing>

    val isSuccess: Boolean get() = this is Success
    val isFailure: Boolean get() = this is Failure

    fun getOrNull(): T? = (this as? Success)?.value
    fun errorOrNull(): AgentError? = (this as? Failure)?.error
}
