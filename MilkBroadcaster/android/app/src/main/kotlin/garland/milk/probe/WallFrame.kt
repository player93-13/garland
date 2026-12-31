package garland.milk.probe

import java.io.Closeable
import kotlin.math.roundToInt
import kotlin.math.sqrt

/**
 * Кадр прошивки espAll: Color px[16][28], R, G, B, по колонкам, y = 0 сверху.
 * Это вся видеостена; ёлка сама берёт из неё свою часть.
 */
object WallFrame {
    const val WIDTH = 16
    const val HEIGHT = 28
    const val BYTES = WIDTH * HEIGHT * 3

    fun offset(x: Int, y: Int): Int = (x * HEIGHT + y) * 3

    fun mirrored(frame: ByteArray): ByteArray {
        val result = ByteArray(BYTES)
        val column = HEIGHT * 3
        for (x in 0 until WIDTH) {
            frame.copyInto(result, offset(WIDTH - 1 - x, 0), x * column, (x + 1) * column)
        }
        return result
    }
}

/** Рисует кадр стены по последнему окну звука. */
interface WallRenderer : Closeable {
    fun render(window: FloatArray, brightness: Float): ByteArray

    override fun close() = Unit
}

/**
 * Ужимает картинку RGBA (строки снизу вверх, как их отдаёт glReadPixels) до стены.
 * Среднеквадратичное вместо среднего: тонкие яркие линии MilkDrop не тонут в чёрном фоне.
 */
fun pictureToWall(rgba: ByteArray, width: Int, height: Int, brightness: Float): ByteArray {
    require(width % WallFrame.WIDTH == 0 && height % WallFrame.HEIGHT == 0)
    require(rgba.size == width * height * 4)
    val cellWidth = width / WallFrame.WIDTH
    val cellHeight = height / WallFrame.HEIGHT
    val scale = brightness.coerceIn(0f, 1f)
    val sums = LongArray(WallFrame.BYTES)

    var at = 0
    for (row in 0 until height) {
        val y = WallFrame.HEIGHT - 1 - row / cellHeight
        for (column in 0 until width) {
            val cell = WallFrame.offset(column / cellWidth, y)
            for (channel in 0..2) {
                val value = rgba[at + channel].toInt() and 0xFF
                sums[cell + channel] += (value * value).toLong()
            }
            at += 4
        }
    }
    val pixels = (cellWidth * cellHeight).toDouble()
    return ByteArray(WallFrame.BYTES) { (sqrt(sums[it] / pixels) * scale).roundToInt().toByte() }
}
