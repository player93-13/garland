package garland.milk.probe

import java.util.Locale

/** Счётчики одного замера. */
class ProbeStats {
    var polls = 0
        private set
    var fresh = 0
        private set
    var silent = 0
        private set
    var sent = 0
        private set
    var peak = 0f
        private set

    fun addPoll(isFresh: Boolean, windowPeak: Float) {
        polls++
        if (isFresh) fresh++
        if (windowPeak < SILENCE_PEAK) silent++
        peak = maxOf(peak, windowPeak)
    }

    fun addSent() {
        sent++
    }

    fun describe(seconds: Double): String {
        if (polls == 0 || seconds <= 0) return "нет данных"
        return String.format(
            Locale.ROOT,
            "новых окон %.0f/с, пустых %.0f%%, пик %.2f, кадров на стену %.0f/с",
            fresh / seconds,
            100.0 * silent / polls,
            peak,
            sent / seconds,
        )
    }
}

class Snapshot(
    val waveform: FloatArray,
    val frame: ByteArray,
    val lastSecond: String,
    val total: String,
    val networkError: String?,
)

/** Связь сервиса с экраном: оба живут в одном процессе. */
object ProbeState {
    @Volatile var running = false
    @Volatile var snapshot: Snapshot? = null
    @Volatile var error: String? = null
    @Volatile var brightness = 0.4f

    private val finished = mutableListOf<String>()

    fun addResult(line: String) = synchronized(finished) {
        finished.add(line)
        Unit
    }

    fun results(): List<String> = synchronized(finished) { finished.toList() }
}
