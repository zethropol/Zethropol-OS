package org.zethropol.agent.app.persistence

import androidx.room.Dao
import androidx.room.Database
import androidx.room.Entity
import androidx.room.Insert
import androidx.room.OnConflictStrategy
import androidx.room.PrimaryKey
import androidx.room.Query
import androidx.room.RoomDatabase
import org.zethropol.agent.core.DeviceId
import org.zethropol.agent.persistence.CapabilityPolicy
import org.zethropol.agent.persistence.PairedDesktopRecord
import org.zethropol.agent.persistence.PairedDesktopRepository
import org.zethropol.agent.persistence.TrustState

@Entity(tableName = "paired_desktops")
data class PairedDesktopEntity(
    @PrimaryKey val serverDeviceId: String,
    val serverPubKeySpkiDer: ByteArray,
    val serverCertSha256Pin: ByteArray,
    val lastRotationSeq: Long,
    val trustState: String,
    val permissionsActive: Boolean,
    val pendingSessionId: ByteArray?,
    val pendingT2Hash: ByteArray?,
    val pendingTrustExpiresAtEpoch: Long,
    val desktopToAndroidMask: Long,
    val androidToDesktopMask: Long
)

@Dao
interface PairedDesktopDao {
    @Query("SELECT * FROM paired_desktops WHERE serverDeviceId = :id LIMIT 1")
    fun findById(id: String): PairedDesktopEntity?

    @Query("SELECT * FROM paired_desktops")
    fun findAll(): List<PairedDesktopEntity>

    @Insert(onConflict = OnConflictStrategy.REPLACE)
    fun upsert(entity: PairedDesktopEntity)

    @Query("UPDATE paired_desktops SET desktopToAndroidMask = :desktopToAndroidMask, androidToDesktopMask = :androidToDesktopMask WHERE serverDeviceId = :id AND trustState = 'TRUSTED'")
    fun updateCapabilityPolicy(id: String, desktopToAndroidMask: Long, androidToDesktopMask: Long): Int

    @Query("DELETE FROM paired_desktops WHERE serverDeviceId = :id")
    fun deleteById(id: String): Int
}

@Database(entities = [PairedDesktopEntity::class], version = 1, exportSchema = false)
abstract class AgentRoomDatabase : RoomDatabase() {
    abstract fun pairedDesktopDao(): PairedDesktopDao
}

class RoomPairedDesktopRepository(
    private val dao: PairedDesktopDao
) : PairedDesktopRepository {

    override fun findByDeviceId(deviceId: DeviceId): PairedDesktopRecord? =
        dao.findById(deviceId.value)?.toDomain()

    override fun findAll(): List<PairedDesktopRecord> =
        dao.findAll().map { it.toDomain() }

    override fun upsert(record: PairedDesktopRecord) {
        dao.upsert(record.toEntity())
    }

    override fun updateCertPin(deviceId: DeviceId, newCertPin: ByteArray, newRotationSeq: Long): Boolean {
        val cur = findByDeviceId(deviceId) ?: return false
        if (newRotationSeq <= cur.lastRotationSeq || newCertPin.size != 32) return false
        upsert(cur.copy(serverCertSha256Pin = newCertPin.copyOf(), lastRotationSeq = newRotationSeq))
        return true
    }

    override fun updateCapabilityPolicy(deviceId: DeviceId, capabilityPolicy: CapabilityPolicy): Boolean =
        dao.updateCapabilityPolicy(
            id = deviceId.value,
            desktopToAndroidMask = capabilityPolicy.desktopToAndroidMask,
            androidToDesktopMask = capabilityPolicy.androidToDesktopMask
        ) > 0

    override fun revokeTrust(deviceId: DeviceId): Boolean {
        val cur = findByDeviceId(deviceId) ?: return false
        upsert(cur.copy(trustState = TrustState.REVOKED, permissionsActive = false, capabilityPolicy = CapabilityPolicy(0L, 0L)))
        return true
    }

    override fun delete(deviceId: DeviceId): Boolean = dao.deleteById(deviceId.value) > 0

    private fun PairedDesktopEntity.toDomain() = PairedDesktopRecord(
        serverDeviceId = DeviceId.requireValid(serverDeviceId),
        serverPubKeySpkiDer = serverPubKeySpkiDer,
        serverCertSha256Pin = serverCertSha256Pin,
        lastRotationSeq = lastRotationSeq,
        trustState = TrustState.valueOf(trustState),
        permissionsActive = permissionsActive,
        pendingSessionId = pendingSessionId,
        pendingT2Hash = pendingT2Hash,
        pendingTrustExpiresAtEpoch = pendingTrustExpiresAtEpoch,
        capabilityPolicy = CapabilityPolicy(desktopToAndroidMask, androidToDesktopMask)
    )

    private fun PairedDesktopRecord.toEntity() = PairedDesktopEntity(
        serverDeviceId = serverDeviceId.value,
        serverPubKeySpkiDer = serverPubKeySpkiDer,
        serverCertSha256Pin = serverCertSha256Pin,
        lastRotationSeq = lastRotationSeq,
        trustState = trustState.name,
        permissionsActive = permissionsActive,
        pendingSessionId = pendingSessionId,
        pendingT2Hash = pendingT2Hash,
        pendingTrustExpiresAtEpoch = pendingTrustExpiresAtEpoch,
        desktopToAndroidMask = capabilityPolicy.desktopToAndroidMask,
        androidToDesktopMask = capabilityPolicy.androidToDesktopMask
    )
}
