package garland.milk.probe

import org.junit.Assert.assertEquals
import org.junit.Test

class TimelineTest {
    private fun sample(at: Int, place: String, fps: Double) =
        SecondSample(at, place, "пресет", fps, 5.0, 4.0, 1.0)

    @Test
    fun logsOnlyMovesAndSlowdowns() {
        val timeline = Timeline { "среда" }
        for (second in 1..10) timeline.add(sample(second, "на экране", 30.0))
        for (second in 11..30) timeline.add(sample(second, "в фоне", 30.0))
        for (second in 31..40) timeline.add(sample(second, "в фоне", 0.5))
        timeline.add(sample(41, "на экране", 30.0))

        val tail = "кадр 5 мс, процессор 4, очередь 1; среда; пресет"
        assertEquals(
            "\n  +1 с теперь, на экране: 30.0 кадр/с, $tail" +
                "\n  +11 с теперь, в фоне: 30.0 кадр/с, $tail" +
                "\n  +31 с ПРОВАЛ, в фоне: 0.5 кадр/с, $tail" +
                "\n  +41 с ожило, на экране: 30.0 кадр/с, $tail",
            timeline.describe(),
        )
    }

    @Test
    fun longLogIsCut() {
        val timeline = Timeline { "" }
        for (second in 1..100) timeline.add(sample(second, "в фоне", if (second % 2 == 0) 30.0 else 1.0))
        assertEquals(20, timeline.describe().count { it == '\n' })
    }
}
