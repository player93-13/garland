package garland.milk.probe

import android.graphics.Bitmap
import java.util.concurrent.ConcurrentLinkedQueue

enum class Picture(val title: String) {
    MILKDROP("MilkDrop (projectM)"),
    EQUALIZER("Эквалайзер"),
}

enum class PresetStep { PREVIOUS, RANDOM, NEXT }

class Snapshot(
    val waveform: FloatArray,
    val frame: ByteArray,
    val lastSecond: String,
    val total: String,
    val networkError: String?,
    val picture: Bitmap?,
    val preset: String?,
)

/** Связь сервиса с экраном: оба живут в одном процессе. */
object ProbeState {
    @Volatile var running = false
    @Volatile var snapshot: Snapshot? = null
    @Volatile var error: String? = null
    @Volatile var brightness = 0.4f
    @Volatile var mirror = true
    @Volatile var autoSwitch = true

    /** Экран открыт: только тогда есть смысл копировать картинку для предпросмотра. */
    @Volatile var visible = false
    @Volatile var inPip = false

    val presetSteps = ConcurrentLinkedQueue<PresetStep>()

    private val finished = mutableListOf<String>()

    fun addResult(line: String) = synchronized(finished) {
        finished.add(line)
        Unit
    }

    fun results(): List<String> = synchronized(finished) { finished.toList() }
}
