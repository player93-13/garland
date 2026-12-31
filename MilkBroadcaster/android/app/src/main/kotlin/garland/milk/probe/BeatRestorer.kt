package garland.milk.probe

import kotlin.math.PI
import kotlin.math.cos
import kotlin.math.sqrt

/**
 * Возвращает удары в сигнал Visualizer с SCALING_MODE_NORMALIZED.
 *
 * Нормализация растягивает каждый буфер до полной шкалы, поэтому удар бочки не делает
 * его громче, зато придавливает середину и верх. По этому провалу и восстанавливаем
 * громкость: держим середину около её среднего уровня.
 */
class BeatRestorer(sampleRate: Int) {
    private val hann = FloatArray(SIZE) { (0.5 - 0.5 * cos(2.0 * PI * it / SIZE)).toFloat() }
    private val re = FloatArray(SIZE)
    private val im = FloatArray(SIZE)
    private val from = (400 * SIZE / sampleRate).coerceAtLeast(1)
    private val to = (8_000 * SIZE / sampleRate).coerceAtMost(SIZE / 2)
    private var usual = 0f

    fun restore(window: FloatArray) {
        val middle = middleLevel(window)
        usual = if (usual == 0f) middle else usual + (middle - usual) * FOLLOW
        val gain = (usual / (middle + 1e-6f)).coerceIn(0.1f, 1.5f)
        for (i in window.indices) window[i] = (window[i] * gain).coerceIn(-1f, 1f)
    }

    fun reset() {
        usual = 0f
    }

    private fun middleLevel(window: FloatArray): Float {
        val start = window.size - SIZE
        for (i in 0 until SIZE) {
            re[i] = window[start + i] * hann[i]
            im[i] = 0f
        }
        fft(re, im)
        var sum = 0f
        for (bin in from until to) sum += re[bin] * re[bin] + im[bin] * im[bin]
        return sqrt(sum) / SIZE
    }

    private companion object {
        const val SIZE = 512

        /** Около 0,7 с при опросе 60 Гц. */
        const val FOLLOW = 0.025f
    }
}
