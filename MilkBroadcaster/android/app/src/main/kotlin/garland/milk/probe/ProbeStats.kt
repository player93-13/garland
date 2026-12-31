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

    private var renders = 0
    private var renderNanos = 0L
    private var slowestNanos = 0L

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

    /** Время от звука до готового кадра. */
    fun addRender(nanos: Long) {
        renders++
        renderNanos += nanos
        slowestNanos = maxOf(slowestNanos, nanos)
    }

    fun addSent() {
        sent++
    }

    fun describe(seconds: Double): String {
        if (polls == 0 || seconds <= 0) return "нет данных"
        return String.format(
            Locale.ROOT,
            "новых окон %.0f/с, пустых %.0f%%, пик %.2f, динамика %d дБ, " +
                "кадр %.1f мс (макс. %.0f), на стену %.0f/с",
            fresh / seconds,
            100.0 * silent / polls,
            peak,
            dynamicsDb(),
            renderNanos / 1e6 / maxOf(1, renders),
            slowestNanos / 1e6,
            sent / seconds,
        )
    }
}

/** Время кадра по пресетам: показывает, какие не тянет телефон. */
class PresetCosts {
    private class Cost(var frames: Int = 0, var nanos: Long = 0)

    private val costs = HashMap<String, Cost>()

    fun add(preset: String, nanos: Long) {
        val cost = costs.getOrPut(preset) { Cost() }
        cost.frames++
        cost.nanos += nanos
    }

    /** До пяти самых тяжёлых пресетов со средним кадром дольше [limitMs]. */
    fun heaviest(limitMs: Double): String = costs
        .mapValues { it.value.nanos / 1e6 / it.value.frames }
        .filterValues { it > limitMs }
        .entries
        .sortedByDescending { it.value }
        .take(5)
        .joinToString("; ") { String.format(Locale.ROOT, "%s — %.0f мс", it.key, it.value) }
}

/** На что уходит время, когда приложения не видно, а экран включён. Всё в наносекундах. */
class BackgroundTimes {
    private var frames = 0
    private var sound = 0L
    private var draw = 0L
    private var read = 0L
    private var pause = 0L
    private var whole = 0L

    fun add(soundNanos: Long, drawNanos: Long, readNanos: Long, pauseNanos: Long, wholeNanos: Long) {
        frames++
        sound += soundNanos
        draw += drawNanos
        read += readNanos
        pause += pauseNanos
        whole += wholeNanos
    }

    fun describe(): String {
        if (frames == 0 || whole == 0L) return ""
        fun average(nanos: Long) = nanos / 1e6 / frames
        return String.format(
            Locale.ROOT,
            "в фоне %.1f кадр/с: звук %.0f, рисование %.0f, чтение %.0f, паузы %.0f мс",
            frames * 1e9 / whole,
            average(sound),
            average(draw),
            average(read),
            average(pause),
        )
    }
}
