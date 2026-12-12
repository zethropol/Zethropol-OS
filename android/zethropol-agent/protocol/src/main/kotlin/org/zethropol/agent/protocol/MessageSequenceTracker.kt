package org.zethropol.agent.protocol

import org.zethropol.agent.core.AgentError
import org.zethropol.agent.core.AgentErrorCode
import org.zethropol.agent.core.AgentResult

/**
 * Tracks strictly monotonic directional message sequence numbers (client_msg_id and server_msg_id).
 * Rejects zero, duplicate, skipped, or overflowing counters.
 */
class MessageSequenceTracker {
    private var lastClientMsgId: Long = 0L
    private var lastServerMsgId: Long = 0L

    fun nextClientMsgId(): AgentResult<Int> {
        if (lastClientMsgId >= MAX_UINT32_SIGNED) {
            return AgentResult.Failure(AgentError(AgentErrorCode.COUNTER_OVERFLOW, "client_msg_id overflow"))
        }
        lastClientMsgId += 1L
        return AgentResult.Success(lastClientMsgId.toInt())
    }

    fun nextServerMsgId(): AgentResult<Int> {
        if (lastServerMsgId >= MAX_UINT32_SIGNED) {
            return AgentResult.Failure(AgentError(AgentErrorCode.COUNTER_OVERFLOW, "server_msg_id overflow"))
        }
        lastServerMsgId += 1L
        return AgentResult.Success(lastServerMsgId.toInt())
    }

    fun acceptClientMsgId(clientMsgId: Int, serverMsgId: Int): AgentResult<Unit> {
        if (serverMsgId != 0 || clientMsgId <= 0) {
            return AgentResult.Failure(AgentError(AgentErrorCode.INVALID_STATE, "Invalid directional counters for client message."))
        }
        val expected = lastClientMsgId + 1L
        if (clientMsgId.toLong() != expected) {
            return AgentResult.Failure(
                AgentError(AgentErrorCode.COUNTER_REPLAY_OR_GAP, "Expected client_msg_id=$expected, got $clientMsgId")
            )
        }
        lastClientMsgId = expected
        return AgentResult.Success(Unit)
    }

    fun acceptServerMsgId(clientMsgId: Int, serverMsgId: Int): AgentResult<Unit> {
        if (clientMsgId != 0 || serverMsgId <= 0) {
            return AgentResult.Failure(AgentError(AgentErrorCode.INVALID_STATE, "Invalid directional counters for server message."))
        }
        val expected = lastServerMsgId + 1L
        if (serverMsgId.toLong() != expected) {
            return AgentResult.Failure(
                AgentError(AgentErrorCode.COUNTER_REPLAY_OR_GAP, "Expected server_msg_id=$expected, got $serverMsgId")
            )
        }
        lastServerMsgId = expected
        return AgentResult.Success(Unit)
    }

    fun reset() {
        lastClientMsgId = 0L
        lastServerMsgId = 0L
    }

    companion object {
        private const val MAX_UINT32_SIGNED: Long = Int.MAX_VALUE.toLong()
    }
}
