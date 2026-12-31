package garland.milk.probe

import android.annotation.SuppressLint
import android.media.AudioAttributes
import android.media.AudioFormat
import android.media.AudioPlaybackCaptureConfiguration
import android.media.AudioRecord
import android.media.MediaRecorder
import android.media.audiofx.Visualizer
import android.media.projection.MediaProjection
import android.os.SystemClock
import java.io.Closeable
import java.io.IOException
import kotlin.math.PI
import kotlin.math.pow
import kotlin.math.sin

enum class SourceKind(val title: String) {
    VISUALIZER("Visualizer (системный микс)"),
    PLAYBACK("Захват воспроизведения"),
    MICROPHONE("Микрофон"),
    TEST("Тест стены (без звука)"),
}

/** Источник моно-сигнала -1..1. Все вызовы идут из одного рабочего потока. */
interface SampleSource : Closeable {
    val sampleRate: Int
    val windowSize: Int

    /** Кладёт в [window] последние сэмплы. true, если с прошлого раза пришли новые данные. */
    fun poll(window: FloatArray): Boolean

    /** Подробности источника для отчёта. */
    fun describe(): String = ""
}

/**
 * Общий выход телефона. Опрашиваем сами: колбэк Visualizer ограничен 20 Гц.
 *
 * Сигнал 8-битный и зависит от громкости телефона. Пока громко, берём его как есть. На тихой
 * громкости от него остаются 2–3 ступеньки, тогда просим систему нормализовать и сами
 * возвращаем стёртые удары.
 */
class VisualizerSource : SampleSource {
    private val visualizer = Visualizer(0)
    override val sampleRate: Int
    override val windowSize: Int
    private var current: ByteArray
    private var previous: ByteArray
    private val restorer: BeatRestorer

    private val measurement = Visualizer.MeasurementPeakRms()
    private var normalized = true
    private var polls = 0
    private var normalizedPolls = 0
    private var quietestDb = 0
    private var loudestDb = SILENCE_DB
    private var gain = 1f

    init {
        try {
            visualizer.setEnabled(false)
            val size = Visualizer.getCaptureSizeRange()[1]
            requireSuccess("setCaptureSize", visualizer.setCaptureSize(size))
            requireSuccess(
                "setScalingMode",
                visualizer.setScalingMode(Visualizer.SCALING_MODE_NORMALIZED),
            )
            requireSuccess(
                "setMeasurementMode",
                visualizer.setMeasurementMode(Visualizer.MEASUREMENT_MODE_PEAK_RMS),
            )
            requireSuccess("setEnabled", visualizer.setEnabled(true))
            windowSize = size
            sampleRate = visualizer.samplingRate / 1000 // API отдаёт миллигерцы
            current = ByteArray(size)
            previous = ByteArray(size)
            restorer = BeatRestorer(sampleRate)
        } catch (e: Exception) {
            visualizer.release()
            throw e
        }
    }

    override fun poll(window: FloatArray): Boolean {
        requireSuccess("getMeasurementPeakRms", visualizer.getMeasurementPeakRms(measurement))
        val peakDb = measurement.mPeak / 100 // API отдаёт сотые доли дБ
        polls++
        if (peakDb > SILENCE_DB) {
            quietestDb = minOf(quietestDb, peakDb)
            loudestDb = maxOf(loudestDb, peakDb)
            chooseScaling(peakDb)
        }
        if (normalized) normalizedPolls++

        requireSuccess("getWaveForm", visualizer.getWaveForm(current))
        for (i in window.indices) {
            window[i] = ((current[i].toInt() and 0xFF) - 128) / 128f
        }
        if (normalized) {
            restorer.restore(window)
        } else {
            // Измеритель помнит полсекунды, поэтому удары внутри такта он не сглаживает.
            val target = (0.9f / 10f.pow(peakDb / 20f)).coerceIn(1f, MAX_GAIN)
            gain += (target - gain) * 0.02f
            for (i in window.indices) window[i] = (window[i] * gain).coerceIn(-1f, 1f)
        }
        val fresh = !current.contentEquals(previous)
        previous = current.also { current = previous }
        return fresh
    }

    override fun describe(): String =
        if (loudestDb == SILENCE_DB) {
            "измеритель молчит"
        } else {
            "громкость $quietestDb…$loudestDb дБ, нормализация ${100 * normalizedPolls / maxOf(1, polls)}%"
        }

    /** Разные пороги, чтобы режим не прыгал на границе. */
    private fun chooseScaling(peakDb: Int) {
        val wanted = if (normalized) peakDb < LOUD_DB else peakDb < QUIET_DB
        if (wanted == normalized) return
        val mode = if (wanted) Visualizer.SCALING_MODE_NORMALIZED else Visualizer.SCALING_MODE_AS_PLAYED
        requireSuccess("setScalingMode", visualizer.setScalingMode(mode))
        normalized = wanted
        gain = 1f
        restorer.reset()
    }

    override fun close() {
        visualizer.release()
    }

    private fun requireSuccess(call: String, status: Int) {
        if (status != Visualizer.SUCCESS) throw IOException("Visualizer.$call: код $status")
    }

    private companion object {
        const val SILENCE_DB = -96
        const val QUIET_DB = -20
        const val LOUD_DB = -14
        const val MAX_GAIN = 8f
    }
}

/** Микрофон или захват воспроизведения: оба отдают обычный PCM через AudioRecord. */
class PcmSource private constructor(private val record: AudioRecord) : SampleSource {
    override val sampleRate = RATE
    override val windowSize = 1024
    private val chunk = ShortArray(1024)
    private val history = FloatArray(windowSize)

    init {
        try {
            check(record.state == AudioRecord.STATE_INITIALIZED) { "AudioRecord не создан" }
            record.startRecording()
            check(record.recordingState == AudioRecord.RECORDSTATE_RECORDING) {
                "AudioRecord не начал запись"
            }
        } catch (e: Exception) {
            record.release()
            throw e
        }
    }

    override fun poll(window: FloatArray): Boolean {
        var fresh = false
        while (true) {
            val count = record.read(chunk, 0, chunk.size, AudioRecord.READ_NON_BLOCKING)
            if (count < 0) throw IOException("AudioRecord.read: код $count")
            if (count == 0) break
            fresh = true
            history.copyInto(history, 0, count, history.size)
            for (i in 0 until count) {
                history[history.size - count + i] = chunk[i] / 32768f
            }
            if (count < chunk.size) break
        }
        history.copyInto(window)
        return fresh
    }

    override fun close() {
        record.release()
    }

    // RECORD_AUDIO проверяет MainActivity до запуска сервиса.
    @SuppressLint("MissingPermission")
    companion object {
        private const val RATE = 48_000

        fun microphone(): PcmSource =
            PcmSource(builder().setAudioSource(MediaRecorder.AudioSource.MIC).build())

        fun playback(projection: MediaProjection): PcmSource {
            val config = AudioPlaybackCaptureConfiguration.Builder(projection)
                .addMatchingUsage(AudioAttributes.USAGE_MEDIA)
                .addMatchingUsage(AudioAttributes.USAGE_GAME)
                .addMatchingUsage(AudioAttributes.USAGE_UNKNOWN)
                .build()
            return PcmSource(builder().setAudioPlaybackCaptureConfig(config).build())
        }

        private fun builder(): AudioRecord.Builder {
            val minimum = AudioRecord.getMinBufferSize(
                RATE,
                AudioFormat.CHANNEL_IN_MONO,
                AudioFormat.ENCODING_PCM_16BIT,
            )
            return AudioRecord.Builder()
                .setAudioFormat(
                    AudioFormat.Builder()
                        .setSampleRate(RATE)
                        .setChannelMask(AudioFormat.CHANNEL_IN_MONO)
                        .setEncoding(AudioFormat.ENCODING_PCM_16BIT)
                        .build(),
                )
                .setBufferSizeInBytes(maxOf(minimum * 2, 8192))
        }
    }
}

/** Бегущий по частотам тон: проверяет стену и сеть отдельно от захвата звука. */
class TestSource : SampleSource {
    override val sampleRate = 48_000
    override val windowSize = 1024

    override fun poll(window: FloatArray): Boolean {
        val progress = (SystemClock.elapsedRealtime() % 4000L) / 4000.0
        val hz = 50.0 * 200.0.pow(progress)
        for (i in window.indices) {
            window[i] = (0.5 * sin(2.0 * PI * hz * i / sampleRate)).toFloat()
        }
        return true
    }

    override fun close() = Unit
}
