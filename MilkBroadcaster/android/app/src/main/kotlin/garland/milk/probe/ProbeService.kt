package garland.milk.probe

import android.app.Activity
import android.app.Notification
import android.app.NotificationChannel
import android.app.NotificationManager
import android.app.PendingIntent
import android.app.Service
import android.content.Context
import android.content.Intent
import android.content.pm.ServiceInfo
import android.media.AudioAttributes
import android.media.AudioDeviceInfo
import android.media.AudioManager
import android.media.projection.MediaProjection
import android.media.projection.MediaProjectionManager
import android.os.Handler
import android.os.IBinder
import android.os.Looper
import android.util.Log
import java.util.Locale
import java.util.concurrent.locks.LockSupport

/** Держит захват и отправку, пока пользователь сидит в плеере. */
class ProbeService : Service() {
    private var worker: Thread? = null
    private var projection: MediaProjection? = null
    @Volatile private var stopping = false

    override fun onBind(intent: Intent?): IBinder? = null

    override fun onStartCommand(intent: Intent?, flags: Int, startId: Int): Int {
        if (intent == null || worker != null) return START_NOT_STICKY

        val kind = SourceKind.valueOf(intent.getStringExtra(EXTRA_KIND)!!)
        try {
            startForeground(NOTIFICATION_ID, notification(kind), serviceType(kind))
            if (kind == SourceKind.PLAYBACK) projection = openProjection(intent)
        } catch (e: Exception) {
            fail(e)
            stopSelf()
            return START_NOT_STICKY
        }

        val host = intent.getStringExtra(EXTRA_HOST).orEmpty()
        val label = intent.getStringExtra(EXTRA_LABEL).orEmpty()
        ProbeState.error = null
        ProbeState.snapshot = null
        ProbeState.running = true
        worker = Thread({ work(kind, host, label) }, "probe").also { it.start() }
        return START_NOT_STICKY
    }

    override fun onDestroy() {
        stopping = true
        worker?.join(1000)
        projection?.stop()
        ProbeState.running = false
        super.onDestroy()
    }

    private fun work(kind: SourceKind, host: String, label: String) {
        val startedAt = System.nanoTime()
        val total = ProbeStats()
        var failure: String? = null
        try {
            openSource(kind).use { source ->
                val sender = WallSender.parse(host)?.let { WallSender(it) }
                try {
                    loop(source, sender, total, startedAt)
                    sender?.send(ByteArray(WallFrame.BYTES)) // погасить стену
                } finally {
                    sender?.close()
                }
            }
        } catch (e: Exception) {
            failure = fail(e)
        } finally {
            val seconds = (System.nanoTime() - startedAt) / 1e9
            ProbeState.addResult(
                buildString {
                    append(kind.title)
                    if (label.isNotBlank()) append(" | ").append(label)
                    append(" | выход: ").append(outputName())
                    append(String.format(Locale.ROOT, " | %.0f с | ", seconds))
                    append(total.describe(seconds))
                    if (failure != null) append(" | ошибка: ").append(failure)
                },
            )
            Handler(Looper.getMainLooper()).post { stopSelf() }
        }
    }

    private fun loop(source: SampleSource, sender: WallSender?, total: ProbeStats, startedAt: Long) {
        val window = FloatArray(source.windowSize)
        val renderer = EqualizerRenderer(source.windowSize, source.sampleRate)
        var second = ProbeStats()
        var secondStartedAt = startedAt
        var lastSecond = "измеряю…"
        var tick = 0L
        var nextTickAt = System.nanoTime()

        while (!stopping) {
            val fresh = source.poll(window)
            val peak = peakOf(window)
            val rms = rmsOf(window)
            total.addPoll(fresh, peak, rms)
            second.addPoll(fresh, peak, rms)

            // Опрос 60 Гц, стена 30 кадров/с, как в VideoBroadcaster по умолчанию.
            if (tick++ % 2 == 0L) {
                val frame = renderer.render(window, ProbeState.brightness)
                if (sender != null && sender.send(frame)) {
                    total.addSent()
                    second.addSent()
                }

                val now = System.nanoTime()
                if (now - secondStartedAt >= 1_000_000_000L) {
                    lastSecond = second.describe((now - secondStartedAt) / 1e9)
                    second = ProbeStats()
                    secondStartedAt = now
                }
                ProbeState.snapshot = Snapshot(
                    window.copyOf(),
                    frame,
                    lastSecond,
                    total.describe((now - startedAt) / 1e9),
                    sender?.lastError,
                )
            }

            nextTickAt += TICK_NANOS
            val wait = nextTickAt - System.nanoTime()
            if (wait > 0) LockSupport.parkNanos(wait) else nextTickAt = System.nanoTime()
        }
    }

    private fun openSource(kind: SourceKind): SampleSource = when (kind) {
        SourceKind.VISUALIZER -> VisualizerSource()
        SourceKind.PLAYBACK -> PcmSource.playback(checkNotNull(projection))
        SourceKind.MICROPHONE -> PcmSource.microphone()
        SourceKind.TEST -> TestSource()
    }

    private fun openProjection(intent: Intent): MediaProjection {
        val data = checkNotNull(intent.getParcelableExtra(EXTRA_PROJECTION, Intent::class.java)) {
            "Нет согласия на захват"
        }
        val manager = getSystemService(MediaProjectionManager::class.java)
        val result = checkNotNull(manager.getMediaProjection(Activity.RESULT_OK, data)) {
            "Система не выдала захват"
        }
        result.registerCallback(
            object : MediaProjection.Callback() {
                override fun onStop() = stopSelf()
            },
            Handler(Looper.getMainLooper()),
        )
        return result
    }

    private fun fail(e: Exception): String {
        Log.e("MilkProbe", "Замер остановлен", e)
        val text = "${e.javaClass.simpleName}: ${e.message}"
        ProbeState.error = text
        return text
    }

    private fun serviceType(kind: SourceKind): Int =
        if (kind == SourceKind.PLAYBACK) {
            ServiceInfo.FOREGROUND_SERVICE_TYPE_MEDIA_PROJECTION
        } else {
            ServiceInfo.FOREGROUND_SERVICE_TYPE_MICROPHONE
        }

    private fun outputName(): String {
        val music = AudioAttributes.Builder().setUsage(AudioAttributes.USAGE_MEDIA).build()
        val device = getSystemService(AudioManager::class.java)
            .getAudioDevicesForAttributes(music)
            .firstOrNull()
            ?: return "неизвестен"
        return when (device.type) {
            AudioDeviceInfo.TYPE_BUILTIN_SPEAKER -> "динамик"
            AudioDeviceInfo.TYPE_BLUETOOTH_A2DP,
            AudioDeviceInfo.TYPE_BLE_HEADSET,
            AudioDeviceInfo.TYPE_BLE_SPEAKER,
            AudioDeviceInfo.TYPE_BLE_BROADCAST,
            -> "Bluetooth"
            AudioDeviceInfo.TYPE_USB_HEADSET, AudioDeviceInfo.TYPE_USB_DEVICE -> "USB"
            else -> "тип ${device.type}"
        }
    }

    private fun notification(kind: SourceKind): Notification {
        getSystemService(NotificationManager::class.java).createNotificationChannel(
            NotificationChannel(CHANNEL_ID, "Замер", NotificationManager.IMPORTANCE_LOW),
        )
        val open = PendingIntent.getActivity(
            this,
            0,
            Intent(this, MainActivity::class.java),
            PendingIntent.FLAG_IMMUTABLE,
        )
        return Notification.Builder(this, CHANNEL_ID)
            .setSmallIcon(R.drawable.ic_probe)
            .setContentTitle("Milk Probe работает")
            .setContentText(kind.title)
            .setContentIntent(open)
            .setOngoing(true)
            .build()
    }

    companion object {
        private const val CHANNEL_ID = "probe"
        private const val NOTIFICATION_ID = 1
        private const val TICK_NANOS = 1_000_000_000L / 60
        private const val EXTRA_KIND = "kind"
        private const val EXTRA_HOST = "host"
        private const val EXTRA_LABEL = "label"
        private const val EXTRA_PROJECTION = "projection"

        fun start(context: Context, kind: SourceKind, host: String, label: String, consent: Intent?) {
            context.startForegroundService(
                Intent(context, ProbeService::class.java)
                    .putExtra(EXTRA_KIND, kind.name)
                    .putExtra(EXTRA_HOST, host)
                    .putExtra(EXTRA_LABEL, label)
                    .putExtra(EXTRA_PROJECTION, consent),
            )
        }

        fun stop(context: Context) {
            context.stopService(Intent(context, ProbeService::class.java))
        }
    }
}
