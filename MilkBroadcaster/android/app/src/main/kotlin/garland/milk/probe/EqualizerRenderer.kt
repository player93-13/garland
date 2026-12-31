package garland.milk.probe

import kotlin.math.PI
import kotlin.math.abs
import kotlin.math.cos
import kotlin.math.log10
import kotlin.math.max
import kotlin.math.pow
import kotlin.math.roundToInt
import kotlin.math.sin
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
}

/** Порог «пустого» окна: чуть больше одного шага 8-битного сигнала Visualizer. */
const val SILENCE_PEAK = 1.5f / 128f

fun peakOf(window: FloatArray): Float {
    var peak = 0f
    for (sample in window) peak = max(peak, abs(sample))
    return peak
}

fun rmsOf(window: FloatArray): Float {
    var sum = 0f
    for (sample in window) sum += sample * sample
    return sqrt(sum / window.size)
}

/** Эквалайзер на 16 полос во всю стену. Размер окна должен быть степенью двойки. */
class EqualizerRenderer(private val size: Int, private val sampleRate: Int) {
    private val hann = FloatArray(size) { (0.5 - 0.5 * cos(2.0 * PI * it / size)).toFloat() }
    private val re = FloatArray(size)
    private val im = FloatArray(size)
    private val edges = bandEdges()
    private val bars = FloatArray(WallFrame.WIDTH)
    private var referenceDb = MIN_REFERENCE_DB

    init {
        require(size >= 64 && size and (size - 1) == 0) { "Размер окна $size не степень двойки" }
        require(sampleRate > 0) { "Частота $sampleRate" }
    }

    fun render(window: FloatArray, brightness: Float): ByteArray {
        require(window.size == size)
        updateBars(window)

        val frame = ByteArray(WallFrame.BYTES)
        for (x in 0 until WallFrame.WIDTH) {
            val height = bars[x] * WallFrame.HEIGHT
            val hue = 300f * x / (WallFrame.WIDTH - 1)
            for (row in 0 until WallFrame.HEIGHT) {
                val value = (height - row).coerceIn(0f, 1f) * brightness.coerceIn(0f, 1f)
                if (value <= 0f) break
                putHue(frame, WallFrame.offset(x, WallFrame.HEIGHT - 1 - row), hue, value)
            }
        }
        return frame
    }

    private fun updateBars(window: FloatArray) {
        if (peakOf(window) < SILENCE_PEAK) {
            for (x in bars.indices) bars[x] = max(0f, bars[x] - FALL_PER_FRAME)
            return
        }

        for (i in 0 until size) {
            re[i] = window[i] * hann[i]
            im[i] = 0f
        }
        fft(re, im)

        val db = FloatArray(WallFrame.WIDTH) { band ->
            var magnitude = 0f
            for (bin in edges[band] until edges[band + 1]) {
                magnitude = max(magnitude, sqrt(re[bin] * re[bin] + im[bin] * im[bin]))
            }
            val hz = edges[band].toFloat() * sampleRate / size
            // Верх в музыке тише низа, поэтому поднимаем его на 3 дБ на октаву.
            20f * log10(magnitude * 4f / size + 1e-6f) + 10f * log10(max(1f, hz / 100f))
        }

        referenceDb = max(max(referenceDb - 0.1f, db.max()), MIN_REFERENCE_DB)
        for (x in bars.indices) {
            val level = ((db[x] - referenceDb + RANGE_DB) / RANGE_DB).coerceIn(0f, 1f)
            bars[x] = max(level, bars[x] - FALL_PER_FRAME)
        }
    }

    /** Логарифмические полосы 40 Гц – 12 кГц, в каждой хотя бы один бин. */
    private fun bandEdges(): IntArray {
        val low = 40.0
        val high = minOf(12_000.0, sampleRate / 2.0)
        val result = IntArray(WallFrame.WIDTH + 1)
        for (i in result.indices) {
            val hz = low * (high / low).pow(i.toDouble() / WallFrame.WIDTH)
            val bin = (hz * size / sampleRate).roundToInt()
            result[i] = if (i == 0) max(1, bin) else max(result[i - 1] + 1, bin)
        }
        return result
    }

    private fun putHue(frame: ByteArray, offset: Int, hue: Float, value: Float) {
        for (channel in 0..2) {
            // HSV с полной насыщенностью: R, G, B сдвинуты на 5, 3 и 1 сектор.
            val k = (5 - 2 * channel + hue / 60f) % 6f
            val level = value * (1f - minOf(k, 4f - k).coerceIn(0f, 1f))
            frame[offset + channel] = (level * 255f).roundToInt().toByte()
        }
    }

    private companion object {
        const val RANGE_DB = 35f
        const val MIN_REFERENCE_DB = -50f
        const val FALL_PER_FRAME = 0.08f
    }
}

/** Radix-2 FFT на месте. */
internal fun fft(re: FloatArray, im: FloatArray) {
    val n = re.size
    var j = 0
    for (i in 1 until n) {
        var bit = n shr 1
        while (j and bit != 0) {
            j = j xor bit
            bit = bit shr 1
        }
        j = j xor bit
        if (i < j) {
            re[i] = re[j].also { re[j] = re[i] }
            im[i] = im[j].also { im[j] = im[i] }
        }
    }

    var length = 2
    while (length <= n) {
        val half = length / 2
        for (k in 0 until half) {
            val angle = -2.0 * PI * k / length
            val wr = cos(angle).toFloat()
            val wi = sin(angle).toFloat()
            var a = k
            while (a < n) {
                val b = a + half
                val tr = re[b] * wr - im[b] * wi
                val ti = re[b] * wi + im[b] * wr
                re[b] = re[a] - tr
                im[b] = im[a] - ti
                re[a] += tr
                im[a] += ti
                a += length
            }
        }
        length *= 2
    }
}
