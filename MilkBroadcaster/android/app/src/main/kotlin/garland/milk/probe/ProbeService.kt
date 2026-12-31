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
import android.os.PowerManager
import android.os.Process
import android.util.Log
import java.util.Locale
import kotlin.random.Random
import java.util.concurrent.locks.LockSupport

/** Держит захват и отправку, пока пользователь сидит в плеере. */
class ProbeService : Service() {
    private var worker: Thread? = null
    private var projection: MediaProjection? = null
    private val presets by lazy { PresetLibrary(assets) }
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
        val picture = Picture.valueOf(intent.getStringExtra(EXTRA_PICTURE)!!)
        ProbeState.error = null
        ProbeState.snapshot = null
        ProbeState.running = true
        worker = Thread({ work(kind, picture, host, label) }, "probe").also { it.start() }
        return START_NOT_STICKY
    }

    override fun onDestroy() {
        stopping = true
        worker?.join(1000)
        projection?.stop()
        ProbeState.running = false
        super.onDestroy()
    }

    private fun work(kind: SourceKind, picture: Picture, host: String, label: String) {
        Process.setThreadPriority(Process.THREAD_PRIORITY_DISPLAY)
        val startedAt = System.nanoTime()
        val total = ProbeStats()
        val costs = PresetCosts()
        val background = BackgroundTimes()
        val system = SystemProbe(this)
        val timeline = Timeline(system::describe)
        var details = ""
        var failure: String? = null
        try {
            openSource(kind).use { source ->
                val sender = WallSender.parse(host)?.let { WallSender(it) }
                try {
                    openRenderer(picture, source).use {
                        loop(source, it, sender, total, costs, background, system, timeline, startedAt)
                    }
                    sender?.send(ByteArray(WallFrame.BYTES)) // погасить стену
                } finally {
                    details = source.describe()
                    sender?.close()
                }
            }
        } catch (e: Exception) {
            failure = fail(e)
        } finally {
            val seconds = (System.nanoTime() - startedAt) / 1e9
            ProbeState.addResult(
                buildString {
                    append(kind.title).append(" | ").append(picture.title)
                    if (label.isNotBlank()) append(" | ").append(label)
                    append(" | выход: ").append(outputName())
                    append(String.format(Locale.ROOT, " | %.0f с | ", seconds))
                    append(total.describe(seconds))
                    if (details.isNotEmpty()) append(" | ").append(details)
                    val hidden = background.describe()
                    if (hidden.isNotEmpty()) append(" | ").append(hidden)
                    val heavy = costs.heaviest(HEAVY_MS)
                    if (heavy.isNotEmpty()) append(" | тяжёлые: ").append(heavy)
                    if (failure != null) append(" | ошибка: ").append(failure)
                    append(timeline.describe())
                },
            )
            Handler(Looper.getMainLooper()).post { stopSelf() }
        }
    }

    private fun loop(
        source: SampleSource,
        renderer: WallRenderer,
        sender: WallSender?,
        total: ProbeStats,
        costs: PresetCosts,
        background: BackgroundTimes,
        system: SystemProbe,
        timeline: Timeline,
        startedAt: Long,
    ) {
        val window = FloatArray(source.windowSize)
        val milk = renderer as? MilkRenderer
        var second = ProbeStats()
        var secondStartedAt = startedAt
        var lastSecond = "измеряю…"
        var tick = 0L
        var nextTickAt = System.nanoTime()
        val power = getSystemService(PowerManager::class.java)
        var screenOn = power.isInteractive
        var soundNanos = 0L
        var pauseNanos = 0L
        var frameStartedAt = System.nanoTime()
        var frames = 0
        var framesNanos = 0L
        var cpuBefore = system.cpuNanos()
        var queueBefore = system.queueNanos()
        var place = "на экране"

        while (!stopping) {
            val pollStartedAt = System.nanoTime()
            val fresh = source.poll(window)
            soundNanos += System.nanoTime() - pollStartedAt
            val peak = peakOf(window)
            val rms = rmsOf(window)
            total.addPoll(fresh, peak, rms)
            second.addPoll(fresh, peak, rms)

            // Опрос 60 Гц, стена 30 кадров/с, как в VideoBroadcaster по умолчанию.
            if (tick++ % 2 == 0L) {
                val renderStartedAt = System.nanoTime()
                milk?.let { switchPreset(it) }
                val frame = renderer.render(window, ProbeState.brightness)
                val renderNanos = System.nanoTime() - renderStartedAt
                total.addRender(renderNanos)
                second.addRender(renderNanos)
                frames++
                framesNanos += renderNanos
                // Первые секунды не в счёт: компиляция шейдеров и плавная смена двух пресетов.
                if (milk != null && milk.secondsOnPreset() >= 3) {
                    costs.add(presets.names[milk.index], renderNanos)
                }

                val outgoing = if (ProbeState.mirror) WallFrame.mirrored(frame) else frame
                if (sender != null && sender.send(outgoing)) {
                    total.addSent()
                    second.addSent()
                }

                val now = System.nanoTime()
                if (!ProbeState.visible && screenOn) {
                    val read = milk?.readNanos ?: 0L
                    background.add(soundNanos, renderNanos - read, read, pauseNanos, now - frameStartedAt)
                }
                soundNanos = 0
                pauseNanos = 0
                frameStartedAt = now
                if (now - secondStartedAt >= 1_000_000_000L) {
                    val seconds = (now - secondStartedAt) / 1e9
                    lastSecond = second.describe(seconds)
                    second = ProbeStats()
                    secondStartedAt = now
                    screenOn = power.isInteractive

                    val cpu = system.cpuNanos()
                    val queue = system.queueNanos()
                    if (screenOn) {
                        place = when {
                            !ProbeState.visible -> "в фоне"
                            ProbeState.inPip -> "окошко"
                            else -> "на экране"
                        }
                    }
                    timeline.add(
                        SecondSample(
                            at = ((now - startedAt) / 1_000_000_000L).toInt(),
                            place = if (screenOn) place else "блокировка (до неё $place)",
                            preset = milk?.let { presets.names[it.index] } ?: "эквалайзер",
                            fps = frames / seconds,
                            frameMs = framesNanos / 1e6 / frames,
                            cpuMs = (cpu - cpuBefore) / 1e6 / frames,
                            queueMs = (queue - queueBefore) / 1e6 / frames,
                        ),
                    )
                    cpuBefore = cpu
                    queueBefore = queue
                    frames = 0
                    framesNanos = 0
                }
                ProbeState.snapshot = Snapshot(
                    window.copyOf(),
                    frame,
                    lastSecond,
                    total.describe((now - startedAt) / 1e9),
                    sender?.lastError,
                    if (ProbeState.visible) milk?.picture() else null,
                    milk?.let { presets.names[it.index] },
                )
            }

            nextTickAt += TICK_NANOS
            val wait = nextTickAt - System.nanoTime()
            if (wait > 0) {
                val pauseStartedAt = System.nanoTime()
                LockSupport.parkNanos(wait)
                pauseNanos += System.nanoTime() - pauseStartedAt
            } else {
                nextTickAt = System.nanoTime()
            }
        }
    }

    private fun openRenderer(picture: Picture, source: SampleSource): WallRenderer = when (picture) {
        Picture.EQUALIZER -> EqualizerRenderer(source.windowSize, source.sampleRate)
        Picture.MILKDROP -> MilkRenderer(presets, FPS).also {
            ProbeState.presetSteps.clear()
            it.show(Random.nextInt(presets.names.size), smooth = false)
        }
    }

    private fun switchPreset(milk: MilkRenderer) {
        val step = ProbeState.presetSteps.poll()
        val target = when {
            step == PresetStep.PREVIOUS -> milk.index - 1
            step == PresetStep.NEXT -> milk.index + 1
            step == PresetStep.RANDOM -> randomOther(milk.index)
            ProbeState.autoSwitch && milk.secondsOnPreset() >= AUTO_SECONDS -> randomOther(milk.index)
            else -> return
        }
        // По кнопке сразу, сам — плавно.
        milk.show(target, smooth = step == null)
    }

    private fun randomOther(current: Int): Int =
        if (presets.names.size < 2) current else current + Random.nextInt(1, presets.names.size)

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
        private const val FPS = 30
        private const val TICK_NANOS = 1_000_000_000L / (FPS * 2)
        private const val HEAVY_MS = 25.0
        const val AUTO_SECONDS = 30
        private const val EXTRA_KIND = "kind"
        private const val EXTRA_PICTURE = "picture"
        private const val EXTRA_HOST = "host"
        private const val EXTRA_LABEL = "label"
        private const val EXTRA_PROJECTION = "projection"

        fun start(
            context: Context,
            kind: SourceKind,
            picture: Picture,
            host: String,
            label: String,
            consent: Intent?,
        ) {
            context.startForegroundService(
                Intent(context, ProbeService::class.java)
                    .putExtra(EXTRA_KIND, kind.name)
                    .putExtra(EXTRA_PICTURE, picture.name)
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
