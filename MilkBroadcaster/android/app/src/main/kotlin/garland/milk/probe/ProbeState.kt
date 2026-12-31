package garland.milk.probe

import java.util.Locale
import kotlin.math.log10
import kotlin.math.roundToInt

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

    /** Громкость непустых окон, шаг 1 дБ: индекс 0 — это 0 дБ, дальше тише. */
    private val loudness = IntArray(91)

    fun addPoll(isFresh: Boolean, windowPeak: Float, windowRms: Float) {
        polls++
        if (isFresh) fresh++
        peak = maxOf(peak, windowPeak)
        if (windowPeak < SILENCE_PEAK) {
            silent++
        } else {
            val db = (-20f * log10(windowRms)).roundToInt()
            loudness[db.coerceIn(loudness.indices)]++
        }
    }

    /** Разница громких и тихих окон (10-й и 90-й процентили). Мало — бит стёрт. */
    fun dynamicsDb(): Int = quieterThan(0.9) - quieterThan(0.1)

    private fun quieterThan(share: Double): Int {
        val target = loudness.sum() * share
        var seen = 0
        for (db in loudness.indices) {
            seen += loudness[db]
            if (seen > 0 && seen >= target) return db
        }
        return 0
    }

    fun addSent() {
        sent++
    }

    fun describe(seconds: Double): String {
        if (polls == 0 || seconds <= 0) return "нет данных"
        return String.format(
            Locale.ROOT,
            "новых окон %.0f/с, пустых %.0f%%, пик %.2f, динамика %d дБ, кадров на стену %.0f/с",
            fresh / seconds,
            100.0 * silent / polls,
            peak,
            dynamicsDb(),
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
