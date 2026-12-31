package garland.milk.probe

import android.content.Context
import android.graphics.Bitmap
import android.graphics.Canvas
import android.graphics.Color
import android.graphics.Paint
import android.view.View

/** Сверху форма волны, ниже картинка MilkDrop и кадр стены (до зеркала). */
class PreviewView(context: Context) : View(context) {
    private val line = Paint(Paint.ANTI_ALIAS_FLAG).apply {
        color = Color.rgb(0, 194, 168)
        strokeWidth = 3f
    }
    private val pixel = Paint()

    /** В маленьком окне «картинка в картинке» нужна только сама картинка. */
    var compact = false

    override fun onDraw(canvas: Canvas) {
        canvas.drawColor(Color.rgb(16, 16, 20))
        val snapshot = ProbeState.snapshot ?: return
        if (compact) {
            val picture = snapshot.picture
            if (picture != null) {
                drawPicture(canvas, picture, 0f, width.toFloat())
            } else {
                drawFrame(canvas, snapshot.frame, 0f, 0f, width.toFloat())
            }
            return
        }
        val waveHeight = height * 0.15f
        drawWave(canvas, snapshot.waveform, waveHeight)
        val picture = snapshot.picture
        if (picture == null) {
            drawFrame(canvas, snapshot.frame, waveHeight, 0f, width.toFloat())
        } else {
            drawPicture(canvas, picture, waveHeight, width / 2f)
            drawFrame(canvas, snapshot.frame, waveHeight, width / 2f, width.toFloat())
        }
    }

    private fun drawPicture(canvas: Canvas, picture: Bitmap, top: Float, right: Float) {
        val scale = minOf(right / picture.width, (height - top) / picture.height)
        canvas.save()
        canvas.translate((right - picture.width * scale) / 2, top + picture.height * scale)
        canvas.scale(scale, -scale) // glReadPixels отдаёт строки снизу вверх
        canvas.drawBitmap(picture, 0f, 0f, null)
        canvas.restore()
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

    private fun drawFrame(canvas: Canvas, frame: ByteArray, top: Float, from: Float, to: Float) {
        val cell = minOf((to - from) / WallFrame.WIDTH, (height - top) / WallFrame.HEIGHT)
        val left = from + (to - from - cell * WallFrame.WIDTH) / 2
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
