package com.unotes.android.data.sync

import android.content.Context
import androidx.work.BackoffPolicy
import androidx.work.Constraints
import androidx.work.CoroutineWorker
import androidx.work.ExistingPeriodicWorkPolicy
import androidx.work.ExistingWorkPolicy
import androidx.work.NetworkType
import androidx.work.OneTimeWorkRequestBuilder
import androidx.work.PeriodicWorkRequestBuilder
import androidx.work.WorkManager
import androidx.work.WorkerParameters
import com.unotes.android.data.auth.AuthManager
import java.util.concurrent.TimeUnit

/**
 * Фоновый Worker для периодической и отложенной синхронизации через WorkManager.
 */
class SyncWorker(
    appContext: Context,
    workerParams: WorkerParameters,
) : CoroutineWorker(appContext, workerParams) {

    override suspend fun doWork(): Result {
        val authManager = AuthManager.getInstance(applicationContext)
        if (!authManager.isAuthenticated()) {
            return Result.success()
        }

        return when (SyncEngine.getInstance(applicationContext).syncNow()) {
            SyncResult.Success,
            SyncResult.NotAuthenticated,
            -> Result.success()

            is SyncResult.AuthError -> Result.failure()

            is SyncResult.RetryableError -> {
                if (runAttemptCount < MAX_RETRY_ATTEMPTS) {
                    Result.retry()
                } else {
                    Result.failure()
                }
            }
        }
    }

    companion object {
        private const val UNIQUE_ONE_TIME_WORK = "unotes_one_time_sync"
        private const val UNIQUE_PERIODIC_WORK = "unotes_periodic_sync"
        private const val MAX_RETRY_ATTEMPTS = 3

        private val networkConstraints: Constraints
            get() = Constraints.Builder()
                .setRequiredNetworkType(NetworkType.CONNECTED)
                .build()

        fun enqueueOneTimeSync(context: Context) {
            val request = OneTimeWorkRequestBuilder<SyncWorker>()
                .setConstraints(networkConstraints)
                .setBackoffCriteria(BackoffPolicy.EXPONENTIAL, 30, TimeUnit.SECONDS)
                .build()

            WorkManager.getInstance(context.applicationContext).enqueueUniqueWork(
                UNIQUE_ONE_TIME_WORK,
                ExistingWorkPolicy.REPLACE,
                request,
            )
        }

        fun schedulePeriodicSync(
            context: Context,
            intervalMinutes: Long = 15L,
        ) {
            val safeInterval = intervalMinutes.coerceAtLeast(15L)
            val request = PeriodicWorkRequestBuilder<SyncWorker>(safeInterval, TimeUnit.MINUTES)
                .setConstraints(networkConstraints)
                .setBackoffCriteria(BackoffPolicy.EXPONENTIAL, 30, TimeUnit.SECONDS)
                .build()

            WorkManager.getInstance(context.applicationContext).enqueueUniquePeriodicWork(
                UNIQUE_PERIODIC_WORK,
                ExistingPeriodicWorkPolicy.KEEP,
                request,
            )
        }

        fun cancelAll(context: Context) {
            val wm = WorkManager.getInstance(context.applicationContext)
            wm.cancelUniqueWork(UNIQUE_ONE_TIME_WORK)
            wm.cancelUniqueWork(UNIQUE_PERIODIC_WORK)
        }
    }
}
