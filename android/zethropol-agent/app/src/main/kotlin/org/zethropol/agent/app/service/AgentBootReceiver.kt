package org.zethropol.agent.app.service

import android.content.BroadcastReceiver
import android.content.Context
import android.content.Intent
import androidx.room.Room
import org.zethropol.agent.app.persistence.AgentRoomDatabase
import org.zethropol.agent.app.persistence.RoomPairedDesktopRepository
import org.zethropol.agent.persistence.TrustState
import java.util.concurrent.Executors

/**
 * Stage 9 Boot / Package-Replaced Receiver.
 * Starts AgentForegroundService on boot ONLY when:
 * 1) auto-start on boot is enabled,
 * 2) user has NOT explicitly stopped the service (USER_STOPPED == false),
 * 3) at least one Trusted desktop pairing exists in Room.
 */
class AgentBootReceiver : BroadcastReceiver() {
    override fun onReceive(context: Context, intent: Intent?) {
        val action = intent?.action ?: return
        if (action != Intent.ACTION_BOOT_COMPLETED && action != Intent.ACTION_MY_PACKAGE_REPLACED) {
            return
        }
        val appCtx = context.applicationContext
        val autoStart = AgentForegroundService.isAutoStartOnBootEnabled(appCtx)
        val userStopped = AgentForegroundService.isUserStopped(appCtx)
        if (!autoStart || userStopped) {
            return
        }
        val pendingResult = goAsync()
        val executor = Executors.newSingleThreadExecutor()
        executor.execute {
            try {
                val db = Room.databaseBuilder(appCtx, AgentRoomDatabase::class.java, "zethropol_agent.db")
                    .fallbackToDestructiveMigration()
                    .build()
                val hasTrusted = try {
                    RoomPairedDesktopRepository(db.pairedDesktopDao())
                        .findAll()
                        .any { it.trustState == TrustState.TRUSTED }
                } finally {
                    db.close()
                }
                if (BootStartDecision.shouldAutoStartOnBoot(autoStart, userStopped, hasTrusted)) {
                    AgentForegroundService.startOrSync(appCtx)
                }
            } catch (_: Exception) {
                // Fail-safe on boot: never crash system broadcast handling
            } finally {
                pendingResult.finish()
                executor.shutdown()
            }
        }
    }
}
