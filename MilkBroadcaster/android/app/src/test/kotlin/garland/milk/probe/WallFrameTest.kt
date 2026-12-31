package garland.milk.probe

import org.junit.Assert.assertArrayEquals
import org.junit.Assert.assertEquals
import org.junit.Test

class WallFrameTest {
    @Test
    fun mirrorSwapsColumnsAndKeepsRowsAndColors() {
        val frame = ByteArray(WallFrame.BYTES)
        val from = WallFrame.offset(0, 5)
        frame[from] = 1
        frame[from + 1] = 2
        frame[from + 2] = 3

        val mirrored = WallFrame.mirrored(frame)

        val to = WallFrame.offset(15, 5)
        assertArrayEquals(byteArrayOf(1, 2, 3), mirrored.copyOfRange(to, to + 3))
        assertEquals(3, mirrored.count { it.toInt() != 0 })
        assertArrayEquals(frame, WallFrame.mirrored(mirrored))
    }

    @Test
    fun pictureIsFlippedAndEachCellIsRootMeanSquare() {
        val width = WallFrame.WIDTH * 2
        val height = WallFrame.HEIGHT * 2
        val rgba = ByteArray(width * height * 4)
        // Нижняя строка GL, третий столбец: один зелёный пиксель из четырёх в клетке (1, 27).
        rgba[2 * 4 + 1] = 200.toByte()
        // Верхняя строка GL, последний столбец: красный, клетка (15, 0).
        rgba[(width * height - 1) * 4] = 100

        val frame = pictureToWall(rgba, width, height, 1f)

        assertEquals(100, frame[WallFrame.offset(1, 27) + 1].toInt() and 0xFF)
        assertEquals(50, frame[WallFrame.offset(15, 0)].toInt() and 0xFF)
        assertEquals(2, frame.count { it.toInt() != 0 })
        assertEquals(40, pictureToWall(rgba, width, height, 0.4f).maxOf { it.toInt() and 0xFF })
    }
}
