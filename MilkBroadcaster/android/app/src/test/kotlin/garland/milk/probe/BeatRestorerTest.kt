package garland.milk.probe

import kotlin.math.PI
import kotlin.math.abs
import kotlin.math.sin
import org.junit.Assert.assertEquals
import org.junit.Assert.assertTrue
import org.junit.Test

class BeatRestorerTest {
    private val rate = 48_000

    /** Аккорд 1 кГц и бас 93,75 Гц, растянутые до полной шкалы, как это делает Android. */
    private fun normalized(bass: Float): FloatArray {
        val raw = FloatArray(1024) {
            (0.1 * sin(2 * PI * 1000 * it / rate) + bass * sin(2 * PI * 93.75 * it / rate)).toFloat()
        }
        val peak = raw.maxOf { abs(it) }
        return FloatArray(raw.size) { raw[it] / peak }
    }

    @Test
    fun kickBecomesLouderThanPauseAgain() {
        val restorer = BeatRestorer(rate)
        var pause = FloatArray(0)
        var kick = FloatArray(0)
        repeat(20) {
            repeat(24) { pause = normalized(0.02f).also(restorer::restore) }
            repeat(6) { kick = normalized(0.4f).also(restorer::restore) }
        }
        val before = rmsOf(normalized(0.4f)) / rmsOf(normalized(0.02f))
        val after = rmsOf(kick) / rmsOf(pause)
        assertTrue("было $before, стало $after", after > before * 1.4f)
    }

    @Test
    fun steadySoundAndSilenceStayAsTheyAre() {
        val restorer = BeatRestorer(rate)
        val expected = normalized(0.1f)
        var actual = FloatArray(0)
        repeat(200) { actual = normalized(0.1f).also(restorer::restore) }
        assertEquals(rmsOf(expected), rmsOf(actual), 0.01f)

        val silence = FloatArray(1024).also(BeatRestorer(rate)::restore)
        assertTrue(silence.all { it == 0f })
    }
}
