package garland.milk.probe

import android.Manifest
import android.accessibilityservice.AccessibilityService
import android.content.Intent
import android.graphics.Bitmap
import android.os.SystemClock
import androidx.test.platform.app.InstrumentationRegistry
import java.io.File
import org.junit.Assert.assertEquals
import org.junit.Assert.assertNull
import org.junit.Assert.assertTrue
import org.junit.Test

/** Приложение целиком: старт, уход домой, «картинка в картинке», стоп. */
class AppSmokeTest {
    private val instrumentation = InstrumentationRegistry.getInstrumentation()
    private val context = instrumentation.targetContext

    @Test
    fun keepsDrawingInPictureInPicture() {
        instrumentation.uiAutomation.grantRuntimePermission(
            context.packageName,
            Manifest.permission.RECORD_AUDIO,
        )
        val activity = instrumentation.startActivitySync(
            Intent(context, MainActivity::class.java).addFlags(Intent.FLAG_ACTIVITY_NEW_TASK),
        )
        ProbeService.start(activity, SourceKind.TEST, Picture.MILKDROP, "", "smoke", null)
        waitFor("первый кадр") { ProbeState.snapshot?.picture != null }
        SystemClock.sleep(1500)
        screenshot("app.png")

        instrumentation.uiAutomation.performGlobalAction(AccessibilityService.GLOBAL_ACTION_HOME)
        waitFor("картинка в картинке") { activity.isInPictureInPictureMode }
        SystemClock.sleep(2000)
        assertTrue("окно должно считаться видимым", ProbeState.visible)
        val before = ProbeState.snapshot
        waitFor("новый кадр") { ProbeState.snapshot !== before }
        screenshot("pip.png")

        ProbeService.stop(context)
        waitFor("отчёт") { ProbeState.results().isNotEmpty() }
        assertNull(ProbeState.error)
        assertEquals(1, ProbeState.results().size)
        File(context.getExternalFilesDir(null), "result.txt").writeText(ProbeState.results().single())
    }

    private fun waitFor(what: String, condition: () -> Boolean) {
        val deadline = SystemClock.elapsedRealtime() + 20_000
        while (!condition()) {
            assertTrue("Не дождались: $what; ${ProbeState.error}", SystemClock.elapsedRealtime() < deadline)
            SystemClock.sleep(100)
        }
    }

    private fun screenshot(name: String) {
        val bitmap = instrumentation.uiAutomation.takeScreenshot() ?: return
        File(context.getExternalFilesDir(null), name).outputStream().use {
            bitmap.compress(Bitmap.CompressFormat.PNG, 100, it)
        }
    }
}
