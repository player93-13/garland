package garland.milk.probe

import android.app.ActivityManager
import android.content.Context
import android.os.Debug
import android.os.PowerManager
import java.io.File

/** Что система даёт нашему рабочему потоку. Вызывать из него же. */
class SystemProbe(context: Context) {
    private val power = context.getSystemService(PowerManager::class.java)
    private val unrestricted = power.isIgnoringBatteryOptimizations(context.packageName)

    /** Чистое время процессора и время в очереди к нему, наносекунды с начала потока. */
    fun cpuNanos(): Long = Debug.threadCpuTimeNanos()

    fun queueNanos(): Long =
        read("/proc/thread-self/schedstat")?.split(' ')?.getOrNull(1)?.toLongOrNull() ?: 0L

    fun describe(): String {
        val process = ActivityManager.RunningAppProcessInfo()
        ActivityManager.getMyMemoryState(process)
        val cores = read("/proc/thread-self/status")
            ?.lineSequence()
            ?.firstOrNull { it.startsWith("Cpus_allowed_list") }
            ?.substringAfter(':')
            ?.trim()
        // Поле 39 в stat — ядро; имя потока в скобках может содержать пробелы.
        val core = read("/proc/thread-self/stat")?.substringAfterLast(") ")?.split(' ')?.getOrNull(36)
        val megahertz = core
            ?.let { read("/sys/devices/system/cpu/cpu$it/cpufreq/scaling_cur_freq") }
            ?.toLongOrNull()
            ?.div(1000)
        return listOf(
            "батарея ${if (unrestricted) "не ограничено" else "оптимизировано"}",
            "энергосбережение ${if (power.isPowerSaveMode) "да" else "нет"}",
            "нагрев ${power.currentThermalStatus}",
            "важность ${process.importance}",
            "ядра ${cores ?: "?"}",
            "сейчас ${core ?: "?"}@${megahertz ?: "?"} МГц",
            "группа ${read("/proc/thread-self/cpuset") ?: "?"}",
        ).joinToString(", ")
    }

    /** Часть файлов Samsung может закрыть, замер из-за этого падать не должен. */
    private fun read(path: String): String? = try {
        File(path).readText().trim()
    } catch (_: java.io.IOException) {
        null
    }
}
