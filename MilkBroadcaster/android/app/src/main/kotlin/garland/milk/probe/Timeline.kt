package garland.milk.probe

import java.util.Locale

/** Итог одной секунды рабочего потока. Миллисекунды — в среднем на кадр. */
class SecondSample(
    val at: Int,
    val place: String,
    val preset: String,
    val fps: Double,
    val frameMs: Double,
    val cpuMs: Double,
    val queueMs: Double,
)

/**
 * Журнал провалов: пишет только смену места (экран, окошко, фон, блокировка)
 * и моменты, когда кадры падают или возвращаются.
 */
class Timeline(private val environment: () -> String) {
    private val lines = mutableListOf<String>()
    private var place = ""
    private var slow = false

    fun add(sample: SecondSample) {
        val nowSlow = sample.fps < SLOW_FPS
        val moved = sample.place != place
        if (!moved && nowSlow == slow) return
        place = sample.place
        val what = when {
            nowSlow && !slow -> "ПРОВАЛ"
            !nowSlow && slow -> "ожило"
            else -> "теперь"
        }
        slow = nowSlow
        if (lines.size >= LIMIT) return
        lines += String.format(
            Locale.ROOT,
            "+%d с %s, %s: %.1f кадр/с, кадр %.0f мс, процессор %.0f, очередь %.0f; %s; %s",
            sample.at, what, sample.place, sample.fps, sample.frameMs, sample.cpuMs, sample.queueMs,
            environment(), sample.preset,
        )
    }

    fun describe(): String = lines.joinToString("") { "\n  $it" }

    private companion object {
        const val SLOW_FPS = 20.0
        const val LIMIT = 20
    }
}
