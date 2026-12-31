package garland.milk.probe

import kotlin.math.PI
import kotlin.math.sin
import org.junit.Assert.assertEquals
import org.junit.Assert.assertTrue
import org.junit.Test

class EqualizerRendererTest {
    private val size = 1024
    private val rate = 48_000

    private fun tone(hz: Double) =
        FloatArray(size) { (0.5 * sin(2 * PI * hz * it / rate)).toFloat() }

    private fun lit(frame: ByteArray, x: Int, y: Int): Boolean {
        val at = WallFrame.offset(x, y)
        return (0..2).any { frame[at + it].toInt() != 0 }
    }

    private fun height(frame: ByteArray, x: Int) = (0 until WallFrame.HEIGHT).count { lit(frame, x, it) }

    private fun tallest(frame: ByteArray) = (0 until WallFrame.WIDTH).maxBy { height(frame, it) }

    @Test
    fun frameMatchesFirmwareLayout() {
        assertEquals(1344, WallFrame.BYTES)
        assertEquals(3, WallFrame.offset(0, 1))
        assertEquals(28 * 3, WallFrame.offset(1, 0))
        assertEquals(1344, EqualizerRenderer(size, rate).render(tone(440.0), 1f).size)
    }

    @Test
    fun spectrumSpansWholeWall() {
        assertEquals(0, tallest(EqualizerRenderer(size, rate).render(tone(50.0), 1f)))
        assertEquals(15, tallest(EqualizerRenderer(size, rate).render(tone(10_000.0), 1f)))
    }

    @Test
    fun barsGrowFromBottomAndFirstColumnIsRed() {
        val frame = EqualizerRenderer(size, rate).render(tone(50.0), 1f)
        val bottom = WallFrame.offset(0, WallFrame.HEIGHT - 1)
        assertEquals(255, frame[bottom].toInt() and 0xFF)
        assertEquals(0, frame[bottom + 1].toInt())
        assertEquals(0, frame[bottom + 2].toInt())
        val quiet = (0 until WallFrame.WIDTH).first { height(frame, it) in 1 until WallFrame.HEIGHT }
        assertTrue(lit(frame, quiet, WallFrame.HEIGHT - 1))
        assertTrue(!lit(frame, quiet, 0))
    }

    @Test
    fun brightnessLimitsEveryByte() {
        val frame = EqualizerRenderer(size, rate).render(tone(1000.0), 0.4f)
        assertEquals(102, frame.maxOf { it.toInt() and 0xFF })
    }

    @Test
    fun silenceFadesToBlack() {
        val renderer = EqualizerRenderer(size, rate)
        renderer.render(tone(1000.0), 1f)
        var frame = ByteArray(0)
        repeat(20) { frame = renderer.render(FloatArray(size), 1f) }
        assertTrue(frame.all { it.toInt() == 0 })
    }

    @Test
    fun statsSeparateSilentAndStaleWindows() {
        val stats = ProbeStats()
        stats.addPoll(isFresh = true, windowPeak = 0.5f, windowRms = 0.1f)
        stats.addPoll(isFresh = false, windowPeak = 0f, windowRms = 0f)
        stats.addSent()
        stats.addRender(4_000_000)
        stats.addRender(8_000_000)
        assertEquals(
            "новых окон 1/с, пустых 50%, пик 0.50, динамика 0 дБ, кадр 6.0 мс (макс. 8), на стену 1/с",
            stats.describe(1.0),
        )
    }

    @Test
    fun heaviestPresetsComeFirstAndLightOnesAreHidden() {
        val costs = PresetCosts()
        costs.add("лёгкий", 10_000_000)
        costs.add("средний", 20_000_000)
        costs.add("средний", 40_000_000)
        costs.add("тяжёлый", 50_000_000)
        assertEquals("тяжёлый — 50 мс; средний — 30 мс", costs.heaviest(25.0))
        assertEquals("", costs.heaviest(60.0))
    }

    @Test
    fun backgroundTimesAreAveragedPerFrame() {
        val times = BackgroundTimes()
        assertEquals("", times.describe())
        times.add(1_000_000, 10_000_000, 1_900_000_000, 20_000_000, 2_000_000_000)
        times.add(3_000_000, 30_000_000, 1_900_000_000, 40_000_000, 2_000_000_000)
        assertEquals(
            "в фоне 0.5 кадр/с: звук 2, рисование 20, чтение 1900, паузы 30 мс",
            times.describe(),
        )
    }

    @Test
    fun dynamicsShowBeatAndIgnoreSilence() {
        val stats = ProbeStats()
        repeat(50) {
            stats.addPoll(isFresh = true, windowPeak = 0.9f, windowRms = 0.5f)
            stats.addPoll(isFresh = true, windowPeak = 0.1f, windowRms = 0.05f)
            stats.addPoll(isFresh = false, windowPeak = 0f, windowRms = 0f)
        }
        assertEquals(20, stats.dynamicsDb())
    }
}
