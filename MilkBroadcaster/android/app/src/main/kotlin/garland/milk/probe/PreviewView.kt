package garland.milk.probe

import android.content.Context
import android.graphics.Canvas
import android.graphics.Color
import android.graphics.Paint
import android.view.View

/** Сверху форма волны, снизу ровно тот кадр, который уходит на стену. */
class PreviewView(context: Context) : View(context) {
    private val line = Paint(Paint.ANTI_ALIAS_FLAG).apply {
        color = Color.rgb(0, 194, 168)
        strokeWidth = 3f
    }
    private val pixel = Paint()

    override fun onDraw(canvas: Canvas) {
        canvas.drawColor(Color.rgb(16, 16, 20))
        val snapshot = ProbeState.snapshot ?: return
        val waveHeight = height * 0.25f
        drawWave(canvas, snapshot.waveform, waveHeight)
        drawFrame(canvas, snapshot.frame, waveHeight)
    }

    private fun drawWave(canvas: Canvas, wave: FloatArray, waveHeight: Float) {
        val middle = waveHeight / 2
        val step = width.toFloat() / (wave.size - 1)
        for (i in 1 until wave.size) {
            canvas.drawLine(
                (i - 1) * step,
                middle - wave[i - 1] * middle,
                i * step,
                middle - wave[i] * middle,
                line,
            )
        }
    }

    private fun drawFrame(canvas: Canvas, frame: ByteArray, top: Float) {
        val cell = minOf(width.toFloat() / WallFrame.WIDTH, (height - top) / WallFrame.HEIGHT)
        val left = (width - cell * WallFrame.WIDTH) / 2
        for (x in 0 until WallFrame.WIDTH) {
            for (y in 0 until WallFrame.HEIGHT) {
                val at = WallFrame.offset(x, y)
                pixel.color = Color.rgb(
                    frame[at].toInt() and 0xFF,
                    frame[at + 1].toInt() and 0xFF,
                    frame[at + 2].toInt() and 0xFF,
                )
                val px = left + x * cell
                val py = top + y * cell
                canvas.drawRect(px + 1, py + 1, px + cell - 1, py + cell - 1, pixel)
            }
        }
    }
}
