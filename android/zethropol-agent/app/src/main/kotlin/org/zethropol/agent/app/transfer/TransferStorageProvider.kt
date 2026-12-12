package org.zethropol.agent.app.transfer

import android.content.Context
import android.content.Intent
import android.net.Uri
import android.os.StatFs
import android.provider.OpenableColumns
import org.json.JSONObject
import java.io.File
import java.io.FileInputStream
import java.io.FileOutputStream
import java.io.InputStream
import java.security.MessageDigest

/**
 * Persisted metadata for resumable file transfers.
 * Every field is validated on resume; file size alone is NEVER trusted.
 */
data class TransferResumeMetadata(
    val transferIdHex: String,
    val sourceDeviceId: String,
    val direction: String,
    val fileName: String,
    val totalBytes: Long,
    val chunkSize: Int,
    val expectedSha256Hex: String,
    val targetUri: String?,
    val receivedBytes: Long
)

data class SourceFileInfo(
    val uri: String,
    val fileName: String,
    val totalBytes: Long,
    val mimeType: String
)

interface SourceFileHandle : AutoCloseable {
    val info: SourceFileInfo
    fun openInputStream(): InputStream?
}

enum class CommitStrategy {
    ATOMIC_RENAME,
    VERIFIED_SAF_COPY
}

sealed class CommitResult {
    data class Success(val strategy: CommitStrategy, val verifiedSha256: ByteArray) : CommitResult()
    data class Failure(val reason: String) : CommitResult()
}

/**
 * Storage abstraction isolating Android SAF / ContentResolver I/O from the transfer state machine
 * so unit tests can run with isolated fake/temp providers without touching real user files.
 */
interface TransferStorageProvider {
    fun openSource(sourceUri: String): SourceFileHandle?
    fun checkAvailableStorageBytes(): Long
    fun getStagingFile(transferIdHex: String): File
    fun loadResumeMetadata(transferIdHex: String): TransferResumeMetadata?
    fun saveResumeMetadata(metadata: TransferResumeMetadata): Boolean
    fun deleteStagingAndMetadata(transferIdHex: String)
    fun destinationExists(targetUri: String): Boolean
    fun commitStagingToDestination(
        stagingFile: File,
        targetUri: String,
        expectedSha256: ByteArray
    ): CommitResult
}

/**
 * Real Android SAF implementation using ContentResolver and app-private staging directory.
 *
 * SAF atomicity note:
 * DocumentFile / ContentResolver providers do NOT guarantee atomic rename across providers.
 * Therefore incoming transfers are staged in app-private storage, verified by SHA-256,
 * streamed into the SAF destination URI, and re-verified by SHA-256 on the destination URI
 * (reported honestly as CommitStrategy.VERIFIED_SAF_COPY, never falsely as ATOMIC_RENAME).
 */
class AndroidSafTransferStorageProvider(
    private val context: Context,
    private val stagingRootDir: File = File(context.filesDir, "zethropol_transfers")
) : TransferStorageProvider {

    init {
        stagingRootDir.mkdirs()
    }

    override fun openSource(sourceUri: String): SourceFileHandle? {
        val uri = try {
            Uri.parse(sourceUri)
        } catch (_: Exception) {
            return null
        }
        val resolver = context.contentResolver
        var displayName = "file.bin"
        var size = -1L
        val mime = resolver.getType(uri) ?: "application/octet-stream"

        try {
            resolver.query(uri, arrayOf(OpenableColumns.DISPLAY_NAME, OpenableColumns.SIZE), null, null, null)?.use { cursor ->
                if (cursor.moveToFirst()) {
                    val nameIdx = cursor.getColumnIndex(OpenableColumns.DISPLAY_NAME)
                    val sizeIdx = cursor.getColumnIndex(OpenableColumns.SIZE)
                    if (nameIdx >= 0 && !cursor.isNull(nameIdx)) {
                        displayName = cursor.getString(nameIdx)
                    }
                    if (sizeIdx >= 0 && !cursor.isNull(sizeIdx)) {
                        size = cursor.getLong(sizeIdx)
                    }
                }
            }
        } catch (_: Exception) {
            return null
        }

        if (size < 0L) {
            // Fallback: measure via AssetFileDescriptor if provider omitted SIZE
            try {
                resolver.openAssetFileDescriptor(uri, "r")?.use { afd ->
                    if (afd.length >= 0L) size = afd.length
                }
            } catch (_: Exception) {
                return null
            }
        }
        if (size < 0L) return null

        val info = SourceFileInfo(
            uri = sourceUri,
            fileName = displayName,
            totalBytes = size,
            mimeType = mime
        )
        return object : SourceFileHandle {
            override val info: SourceFileInfo = info
            override fun openInputStream(): InputStream? = try {
                resolver.openInputStream(uri)
            } catch (_: Exception) {
                null
            }

            override fun close() {
                // Streams are closed by caller
            }
        }
    }

    override fun checkAvailableStorageBytes(): Long {
        return try {
            stagingRootDir.mkdirs()
            val stat = StatFs(stagingRootDir.absolutePath)
            stat.availableBytes
        } catch (_: Exception) {
            0L
        }
    }

    override fun getStagingFile(transferIdHex: String): File {
        stagingRootDir.mkdirs()
        return File(stagingRootDir, "$transferIdHex.part")
    }

    private fun getMetadataFile(transferIdHex: String): File {
        stagingRootDir.mkdirs()
        return File(stagingRootDir, "$transferIdHex.meta.json")
    }

    override fun loadResumeMetadata(transferIdHex: String): TransferResumeMetadata? {
        val metaFile = getMetadataFile(transferIdHex)
        if (!metaFile.exists() || !metaFile.isFile) return null
        return try {
            val json = JSONObject(metaFile.readText(Charsets.UTF_8))
            TransferResumeMetadata(
                transferIdHex = json.getString("transferIdHex"),
                sourceDeviceId = json.getString("sourceDeviceId"),
                direction = json.getString("direction"),
                fileName = json.getString("fileName"),
                totalBytes = json.getLong("totalBytes"),
                chunkSize = json.getInt("chunkSize"),
                expectedSha256Hex = json.getString("expectedSha256Hex"),
                targetUri = if (json.isNull("targetUri")) null else json.getString("targetUri"),
                receivedBytes = json.getLong("receivedBytes")
            )
        } catch (_: Exception) {
            null
        }
    }

    override fun saveResumeMetadata(metadata: TransferResumeMetadata): Boolean {
        return try {
            val target = getMetadataFile(metadata.transferIdHex)
            val tmp = File(stagingRootDir, "${metadata.transferIdHex}.meta.json.tmp")
            val json = JSONObject().apply {
                put("transferIdHex", metadata.transferIdHex)
                put("sourceDeviceId", metadata.sourceDeviceId)
                put("direction", metadata.direction)
                put("fileName", metadata.fileName)
                put("totalBytes", metadata.totalBytes)
                put("chunkSize", metadata.chunkSize)
                put("expectedSha256Hex", metadata.expectedSha256Hex)
                put("targetUri", metadata.targetUri ?: JSONObject.NULL)
                put("receivedBytes", metadata.receivedBytes)
            }
            FileOutputStream(tmp).use { out ->
                out.write(json.toString().toByteArray(Charsets.UTF_8))
                out.fd.sync()
            }
            tmp.renameTo(target)
        } catch (_: Exception) {
            false
        }
    }

    override fun deleteStagingAndMetadata(transferIdHex: String) {
        try {
            getStagingFile(transferIdHex).delete()
            getMetadataFile(transferIdHex).delete()
            File(stagingRootDir, "$transferIdHex.meta.json.tmp").delete()
        } catch (_: Exception) {
        }
    }

    override fun destinationExists(targetUri: String): Boolean {
        val uri = try {
            Uri.parse(targetUri)
        } catch (_: Exception) {
            return false
        }
        return try {
            context.contentResolver.openAssetFileDescriptor(uri, "r")?.use { afd ->
                afd.length > 0L
            } ?: false
        } catch (_: Exception) {
            false
        }
    }

    override fun commitStagingToDestination(
        stagingFile: File,
        targetUri: String,
        expectedSha256: ByteArray
    ): CommitResult {
        val uri = try {
            Uri.parse(targetUri)
        } catch (_: Exception) {
            return CommitResult.Failure("invalid_target_uri")
        }
        val resolver = context.contentResolver
        try {
            val outStream = resolver.openOutputStream(uri, "wt")
                ?: return CommitResult.Failure("cannot_open_destination_output")
            outStream.use { out ->
                FileInputStream(stagingFile).use { input ->
                    val buf = ByteArray(65_536)
                    while (true) {
                        val n = input.read(buf)
                        if (n <= 0) break
                        out.write(buf, 0, n)
                    }
                    out.flush()
                }
            }
            // Re-read destination URI to verify SHA-256 after non-atomic SAF copy
            val verifyStream = resolver.openInputStream(uri)
                ?: return CommitResult.Failure("cannot_reopen_destination_for_verify")
            val digest = MessageDigest.getInstance("SHA-256")
            verifyStream.use { input ->
                val buf = ByteArray(65_536)
                while (true) {
                    val n = input.read(buf)
                    if (n <= 0) break
                    digest.update(buf, 0, n)
                }
            }
            val computed = digest.digest()
            if (!MessageDigest.isEqual(computed, expectedSha256)) {
                return CommitResult.Failure("destination_sha256_mismatch")
            }
            return CommitResult.Success(CommitStrategy.VERIFIED_SAF_COPY, computed)
        } catch (e: Exception) {
            return CommitResult.Failure("saf_commit_io_error:${e.javaClass.simpleName}")
        }
    }

    companion object {
        fun buildOpenDocumentIntent(): Intent =
            Intent(Intent.ACTION_OPEN_DOCUMENT).apply {
                addCategory(Intent.CATEGORY_OPENABLE)
                type = "*/*"
                addFlags(Intent.FLAG_GRANT_READ_URI_PERMISSION)
            }

        fun buildCreateDocumentIntent(fileName: String, mimeType: String = "application/octet-stream"): Intent =
            Intent(Intent.ACTION_CREATE_DOCUMENT).apply {
                addCategory(Intent.CATEGORY_OPENABLE)
                type = mimeType.ifBlank { "application/octet-stream" }
                putExtra(Intent.EXTRA_TITLE, fileName)
                addFlags(Intent.FLAG_GRANT_WRITE_URI_PERMISSION or Intent.FLAG_GRANT_READ_URI_PERMISSION)
            }
    }
}
