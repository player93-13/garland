package garland.milk.probe

import android.content.res.AssetManager
import android.graphics.Bitmap
import android.opengl.EGL14
import android.opengl.EGLConfig
import android.opengl.EGLExt
import android.opengl.GLES30
import android.os.SystemClock
import android.util.Log
import java.io.Closeable
import java.nio.ByteBuffer
import java.nio.ByteOrder

/** Нативная часть, см. milk_jni.cpp. */
object ProjectM {
    init {
        System.loadLibrary("milkprobe")
    }

    external fun create(width: Int, height: Int, fps: Int): Long
    external fun load(handle: Long, data: ByteArray, smooth: Boolean): String?
    external fun render(handle: Long, window: FloatArray)
    external fun destroy(handle: Long)
}

/** GLES 3 без окна: рендер живёт в сервисе и не зависит от экрана. */
class OffscreenGl(width: Int, height: Int) : Closeable {
    private val display = EGL14.eglGetDisplay(EGL14.EGL_DEFAULT_DISPLAY)
    private var context = EGL14.EGL_NO_CONTEXT
    private var surface = EGL14.EGL_NO_SURFACE

    init {
        try {
            val version = IntArray(2)
            verify("eglInitialize", EGL14.eglInitialize(display, version, 0, version, 1))
            val configs = arrayOfNulls<EGLConfig>(1)
            val count = IntArray(1)
            val wanted = intArrayOf(
                EGL14.EGL_RENDERABLE_TYPE, EGLExt.EGL_OPENGL_ES3_BIT_KHR,
                EGL14.EGL_SURFACE_TYPE, EGL14.EGL_PBUFFER_BIT,
                EGL14.EGL_RED_SIZE, 8,
                EGL14.EGL_GREEN_SIZE, 8,
                EGL14.EGL_BLUE_SIZE, 8,
                EGL14.EGL_ALPHA_SIZE, 8,
                EGL14.EGL_NONE,
            )
            verify(
                "eglChooseConfig",
                EGL14.eglChooseConfig(display, wanted, 0, configs, 0, 1, count, 0) && count[0] > 0,
            )
            context = EGL14.eglCreateContext(
                display,
                configs[0],
                EGL14.EGL_NO_CONTEXT,
                intArrayOf(EGL14.EGL_CONTEXT_CLIENT_VERSION, 3, EGL14.EGL_NONE),
                0,
            )
            verify("eglCreateContext", context != EGL14.EGL_NO_CONTEXT)
            surface = EGL14.eglCreatePbufferSurface(
                display,
                configs[0],
                intArrayOf(EGL14.EGL_WIDTH, width, EGL14.EGL_HEIGHT, height, EGL14.EGL_NONE),
                0,
            )
            verify("eglCreatePbufferSurface", surface != EGL14.EGL_NO_SURFACE)
            verify("eglMakeCurrent", EGL14.eglMakeCurrent(display, surface, surface, context))
        } catch (e: Exception) {
            close()
            throw e
        }
    }

    override fun close() {
        EGL14.eglMakeCurrent(
            display,
            EGL14.EGL_NO_SURFACE,
            EGL14.EGL_NO_SURFACE,
            EGL14.EGL_NO_CONTEXT,
        )
        if (surface != EGL14.EGL_NO_SURFACE) EGL14.eglDestroySurface(display, surface)
        if (context != EGL14.EGL_NO_CONTEXT) EGL14.eglDestroyContext(display, context)
        EGL14.eglReleaseThread()
    }

    private fun verify(call: String, ok: Boolean) {
        check(ok) { "$call: 0x${EGL14.eglGetError().toString(16)}" }
    }
}

/** Пресеты из assets, их кладёт туда scripts/fetch_presets.sh. */
class PresetLibrary(private val assets: AssetManager) {
    val names: List<String> = assets.open("presets/index.txt").bufferedReader().use { reader ->
        reader.readLines().filter { it.isNotBlank() }.map { it.removeSuffix(".milk") }
    }

    fun read(index: Int): ByteArray =
        assets.open("presets/%03d.milk".format(index)).use { it.readBytes() }
}

/** MilkDrop через projectM. Создавать, вызывать и закрывать в одном потоке. */
class MilkRenderer(private val presets: PresetLibrary, fps: Int) : WallRenderer {
    private val gl = OffscreenGl(WIDTH, HEIGHT)
    private val handle: Long
    private val pixels = ByteBuffer.allocateDirect(WIDTH * HEIGHT * 4).order(ByteOrder.nativeOrder())
    private val rgba = ByteArray(WIDTH * HEIGHT * 4)
    private val pictures = List(3) {
        Bitmap.createBitmap(WIDTH, HEIGHT, Bitmap.Config.ARGB_8888).apply { setHasAlpha(false) }
    }
    private var nextPicture = 0
    private var switchedAt = 0L

    var index = -1
        private set

    /** Сколько последний кадр ждал готовой картинки от видеоядра. */
    var readNanos = 0L
        private set

    init {
        handle = ProjectM.create(WIDTH, HEIGHT, fps)
        if (handle == 0L) {
            gl.close()
            error("projectM не создался")
        }
    }

    override fun render(window: FloatArray, brightness: Float): ByteArray {
        ProjectM.render(handle, window)
        val drawnAt = System.nanoTime()
        GLES30.glBindFramebuffer(GLES30.GL_READ_FRAMEBUFFER, 0)
        GLES30.glPixelStorei(GLES30.GL_PACK_ALIGNMENT, 4)
        pixels.rewind()
        GLES30.glReadPixels(0, 0, WIDTH, HEIGHT, GLES30.GL_RGBA, GLES30.GL_UNSIGNED_BYTE, pixels)
        pixels.rewind()
        pixels.get(rgba)
        readNanos = System.nanoTime() - drawnAt
        return pictureToWall(rgba, WIDTH, HEIGHT, brightness)
    }

    /** Картинка последнего кадра, перевёрнутая по вертикали. Живёт ещё два вызова. */
    fun picture(): Bitmap {
        val bitmap = pictures[nextPicture]
        nextPicture = (nextPicture + 1) % pictures.size
        // projectM оставляет в альфе мусор, и Bitmap рисовал бы такие места чёрным или белым.
        for (alpha in 3 until rgba.size step 4) rgba[alpha] = -1
        bitmap.copyPixelsFromBuffer(ByteBuffer.wrap(rgba))
        return bitmap
    }

    fun show(target: Int, smooth: Boolean): String? {
        index = Math.floorMod(target, presets.names.size)
        switchedAt = SystemClock.elapsedRealtime()
        val error = ProjectM.load(handle, presets.read(index), smooth)
        if (error != null) Log.w("MilkProbe", "Пресет ${presets.names[index]}: $error")
        return error
    }

    fun secondsOnPreset(): Long = (SystemClock.elapsedRealtime() - switchedAt) / 1000

    override fun close() {
        ProjectM.destroy(handle)
        gl.close()
    }

    companion object {
        // По 8×8 точек на светодиод: стене хватает, а тяжёлые пресеты успевают.
        const val WIDTH = WallFrame.WIDTH * 8
        const val HEIGHT = WallFrame.HEIGHT * 8
    }
}
