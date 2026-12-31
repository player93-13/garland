package garland.milk.probe

import android.graphics.Bitmap
import android.graphics.Canvas
import android.graphics.Color
import android.graphics.Matrix
import android.graphics.Paint
import android.util.Log
import androidx.test.platform.app.InstrumentationRegistry
import java.io.File
import java.util.Locale
import kotlin.math.PI
import kotlin.math.abs
import kotlin.math.exp
import kotlin.math.sin
import org.junit.Assert.assertTrue
import org.junit.Test

/**
 * Прогоняет все пресеты через настоящий projectM и сохраняет, как они выглядят на стене:
 * presets.csv (яркость, контраст, движение) и sheet.png (картинка и кадр стены рядом).
 */
class MilkRendererTest {
    private val context = InstrumentationRegistry.getInstrumentation().targetContext

    @Test
    fun rendersEveryPreset() {
        val library = PresetLibrary(context.assets)
        val out = context.getExternalFilesDir(null)!!
        val rows = (library.names.size + COLUMNS - 1) / COLUMNS
        val sheet = Bitmap.createBitmap(COLUMNS * CELL_W * 2, rows * CELL_H, Bitmap.Config.ARGB_8888)
        val canvas = Canvas(sheet)
        val csv = StringBuilder("index;brightness;contrast;motion;error;name\n")
        var failed = 0
        var visible = 0

        MilkRenderer(library, 30).use { milk ->
            library.names.forEachIndexed { index, name ->
                Log.i("MilkProbeTest", "$index $name")
                val error = milk.show(index, smooth = false)
                if (error != null) failed++

                var previous = ByteArray(WallFrame.BYTES)
                var brightness = 0.0
                var contrast = 0.0
                var motion = 0.0
                for (number in 0 until FRAMES) {
                    val frame = milk.render(music(number), 1f)
                    if (number >= FRAMES - MEASURED) {
                        val levels = frame.map { it.toInt() and 0xFF }
                        val mean = levels.average()
                        brightness += mean / MEASURED
                        contrast += levels.sumOf { abs(it - mean) } / levels.size / MEASURED
                        motion += levels.indices.sumOf {
                            abs(levels[it] - (previous[it].toInt() and 0xFF))
                        }.toDouble() / levels.size / MEASURED
                    }
                    previous = frame
                }
                if (brightness > 3) visible++
                csv.append(
                    String.format(
                        Locale.ROOT,
                        "%d;%.1f;%.1f;%.1f;%s;%s\n",
                        index, brightness, contrast, motion, error.orEmpty().replace('\n', ' '), name,
                    ),
                )
                val left = (index % COLUMNS) * CELL_W * 2f
                val top = (index / COLUMNS) * CELL_H.toFloat()
                draw(canvas, milk.picture(), previous, left, top)
            }
        }

        File(out, "presets.csv").writeText(csv.toString())
        File(out, "sheet.png").outputStream().use { sheet.compress(Bitmap.CompressFormat.PNG, 100, it) }
        assertTrue("Не загрузились: $failed", failed <= library.names.size / 10)
        assertTrue("Видны только $visible", visible >= library.names.size / 2)
    }

    @Test
    fun survivesRestartAndSmoothSwitch() {
        val library = PresetLibrary(context.assets)
        repeat(3) { round ->
            MilkRenderer(library, 30).use { milk ->
                milk.show(round, smooth = false)
                repeat(5) { milk.render(music(it), 0.4f) }
                milk.show(-1, smooth = true)
                repeat(5) { milk.render(music(it), 0.4f) }
                assertTrue(milk.index == library.names.size - 1)
            }
        }
    }

    /** Бочка 120 ударов в минуту и тихий аккорд. */
    private fun music(number: Int) = FloatArray(1024) { i ->
        val t = number / 30.0 + i / 48_000.0
        val beat = t % 0.5
        val kick = 0.7 * exp(-beat * 12) * sin(2 * PI * 60 * beat)
        val chord = 0.08 * (sin(2 * PI * 440 * t) + sin(2 * PI * 1320 * t) + sin(2 * PI * 5000 * t))
        (kick + chord).toFloat()
    }

    private fun draw(canvas: Canvas, picture: Bitmap, frame: ByteArray, left: Float, top: Float) {
        val matrix = Matrix().apply {
            setScale(CELL_W.toFloat() / picture.width, -CELL_H.toFloat() / picture.height)
            postTranslate(left, top + CELL_H)
        }
        canvas.drawBitmap(picture, matrix, Paint(Paint.FILTER_BITMAP_FLAG))
        val paint = Paint()
        val size = CELL_W.toFloat() / WallFrame.WIDTH
        for (x in 0 until WallFrame.WIDTH) {
            for (y in 0 until WallFrame.HEIGHT) {
                val at = WallFrame.offset(x, y)
                paint.color = Color.rgb(
                    frame[at].toInt() and 0xFF,
                    frame[at + 1].toInt() and 0xFF,
                    frame[at + 2].toInt() and 0xFF,
                )
                val px = left + CELL_W + x * size
                val py = top + y * size
                canvas.drawRect(px, py, px + size, py + size, paint)
            }
        }
    }

    private companion object {
        const val COLUMNS = 10
        const val CELL_W = 80
        const val CELL_H = 140
        const val FRAMES = 40
        const val MEASURED = 20
    }
}
