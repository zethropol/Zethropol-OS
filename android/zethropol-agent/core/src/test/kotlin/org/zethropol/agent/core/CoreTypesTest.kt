package org.zethropol.agent.core

import org.junit.jupiter.api.Assertions.assertArrayEquals
import org.junit.jupiter.api.Assertions.assertEquals
import org.junit.jupiter.api.Assertions.assertTrue
import org.junit.jupiter.api.Test

class CoreTypesTest {
    @Test
    fun `valid lowercase UUID v4 is accepted`() {
        val res = DeviceId.parse("11111111-1111-4111-8111-111111111111")
        assertTrue(res.isSuccess)
        assertEquals(36, res.getOrNull()!!.toAsciiBytes().size)
    }

    @Test
    fun `uppercase, non-v4, or unicode UUID is rejected`() {
        assertTrue(DeviceId.parse("11111111-1111-4111-8111-11111111111A").isFailure)
        assertTrue(DeviceId.parse("11111111-1111-1111-8111-111111111111").isFailure)
        assertTrue(DeviceId.parse("11111111-1111-4111-8111-11111111111\u0131").isFailure)
        assertTrue(DeviceId.parse("short").isFailure)
    }

    @Test
    fun `strict lowercase hex codec validates format and length`() {
        val decoded = HexCodec.decodeStrictLower("01020a0f", expectedBytes = 4)
        assertTrue(decoded.isSuccess)
        assertArrayEquals(byteArrayOf(0x01, 0x02, 0x0a, 0x0f), decoded.getOrNull())
        assertEquals("01020a0f", HexCodec.encodeLower(decoded.getOrNull()!!))

        assertTrue(HexCodec.decodeStrictLower("010A").isFailure) // uppercase rejected
        assertTrue(HexCodec.decodeStrictLower("010").isFailure)  // odd length
        assertTrue(HexCodec.decodeStrictLower("0102", expectedBytes = 4).isFailure) // wrong length
    }
}
