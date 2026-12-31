package garland.milk.probe

import android.Manifest
import android.app.Activity
import android.app.PictureInPictureParams
import android.content.ClipData
import android.content.ClipboardManager
import android.content.Intent
import android.content.pm.PackageManager
import android.content.res.Configuration
import android.media.AudioManager
import android.media.projection.MediaProjectionConfig
import android.media.projection.MediaProjectionManager
import android.os.Build
import android.os.Bundle
import android.os.Handler
import android.os.Looper
import android.text.InputType
import android.util.Log
import android.util.Rational
import android.view.View
import android.view.Window
import android.view.WindowInsets
import android.view.WindowManager
import android.widget.Button
import android.widget.CheckBox
import android.widget.EditText
import android.widget.LinearLayout
import android.widget.RadioButton
import android.widget.RadioGroup
import android.widget.ScrollView
import android.widget.SeekBar
import android.widget.TextView
import android.widget.Toast

class MainActivity : Activity() {
    private val handler = Handler(Looper.getMainLooper())
    private val preferences by lazy { getSharedPreferences("probe", MODE_PRIVATE) }

    private lateinit var sources: RadioGroup
    private lateinit var pictures: RadioGroup
    private lateinit var presetButtons: LinearLayout
    private lateinit var preset: TextView
    private lateinit var host: EditText
    private lateinit var label: EditText
    private lateinit var toggle: Button
    private lateinit var status: TextView
    private lateinit var results: TextView
    private lateinit var preview: PreviewView
    private lateinit var column: LinearLayout
    private var pipReady = false

    private val refresh = object : Runnable {
        override fun run() {
            showState()
            handler.postDelayed(this, 33)
        }
    }

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        requestWindowFeature(Window.FEATURE_NO_TITLE)
        window.addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON)
        setContentView(buildLayout())
        updatePip(ProbeState.running)
    }

    // Не onResume/onPause: в «картинке в картинке» экран на паузе, но виден.
    override fun onStart() {
        super.onStart()
        ProbeState.visible = true
        ProbeState.inPip = isInPictureInPictureMode
        handler.post(refresh)
    }

    override fun onStop() {
        ProbeState.visible = false
        handler.removeCallbacks(refresh)
        super.onStop()
    }

    /**
     * Свёрнутому приложению Samsung почти не даёт рисовать (0,5 кадра/с), поэтому при уходе
     * в плеер остаёмся на экране маленьким окном.
     */
    override fun onUserLeaveHint() {
        super.onUserLeaveHint()
        if (!ProbeState.running || isInPictureInPictureMode) return
        try {
            enterPictureInPictureMode(pipParams(true))
        } catch (e: IllegalStateException) {
            Log.w("MilkProbe", "Картинка в картинке недоступна", e)
        }
    }

    override fun onPictureInPictureModeChanged(inPip: Boolean, newConfig: Configuration) {
        super.onPictureInPictureModeChanged(inPip, newConfig)
        ProbeState.inPip = inPip
        val keepOn = WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON
        if (inPip) window.clearFlags(keepOn) else window.addFlags(keepOn)

        val margin = if (inPip) 0 else dp(16)
        column.setPadding(margin, margin, margin, margin)
        for (i in 0 until column.childCount) {
            val child = column.getChildAt(i)
            if (child !== preview) child.visibility = if (inPip) View.GONE else View.VISIBLE
        }
        preview.compact = inPip
        preview.layoutParams = LinearLayout.LayoutParams(
            LinearLayout.LayoutParams.MATCH_PARENT,
            if (inPip) 0 else dp(PREVIEW_DP),
            if (inPip) 1f else 0f,
        )
        showState()
    }

    private fun updatePip(running: Boolean) {
        pipReady = running
        setPictureInPictureParams(pipParams(running))
    }

    private fun pipParams(running: Boolean) = PictureInPictureParams.Builder()
        .setAspectRatio(Rational(WallFrame.WIDTH, WallFrame.HEIGHT))
        .setAutoEnterEnabled(running)
        .build()

    private fun buildLayout(): ScrollView {
        val padding = dp(16)
        column = LinearLayout(this).apply {
            orientation = LinearLayout.VERTICAL
            setPadding(padding, padding, padding, padding)
        }

        pictures = radioGroup(Picture.entries.map { it.title })
        column.addView(pictures)
        sources = radioGroup(SourceKind.entries.map { it.title })
        column.addView(TextView(this).apply { text = "Звук" })
        column.addView(sources)

        host = EditText(this).apply {
            hint = "IP гирлянды (пусто — без отправки)"
            // На телефонной и цифровой клавиатуре Samsung нельзя ввести точку.
            inputType = InputType.TYPE_CLASS_TEXT or InputType.TYPE_TEXT_VARIATION_URI
            setText(preferences.getString(KEY_HOST, null).orEmpty().ifBlank { DEFAULT_HOST })
        }
        column.addView(host)

        label = EditText(this).apply {
            hint = "Что проверяем: плеер, условия"
            inputType = InputType.TYPE_CLASS_TEXT
        }
        column.addView(label)

        column.addView(TextView(this).apply { text = "Яркость" })
        ProbeState.brightness = preferences.getInt(KEY_BRIGHTNESS, 40) / 100f
        column.addView(SeekBar(this).apply {
            max = 100
            progress = (ProbeState.brightness * 100).toInt()
            setOnSeekBarChangeListener(object : SeekBar.OnSeekBarChangeListener {
                override fun onProgressChanged(bar: SeekBar, value: Int, fromUser: Boolean) {
                    ProbeState.brightness = value / 100f
                }

                override fun onStartTrackingTouch(bar: SeekBar) = Unit

                override fun onStopTrackingTouch(bar: SeekBar) {
                    preferences.edit().putInt(KEY_BRIGHTNESS, bar.progress).apply()
                }
            })
        })

        column.addView(checkBox("Зеркалить стену", KEY_MIRROR) { ProbeState.mirror = it })
        column.addView(
            checkBox("Менять пресет каждые ${ProbeService.AUTO_SECONDS} с", KEY_AUTO) {
                ProbeState.autoSwitch = it
            },
        )

        toggle = Button(this).apply { setOnClickListener { onToggle() } }
        column.addView(toggle)

        presetButtons = LinearLayout(this)
        listOf("◀" to PresetStep.PREVIOUS, "Случайный" to PresetStep.RANDOM, "▶" to PresetStep.NEXT)
            .forEach { (title, step) ->
                addPresetButton(title) { ProbeState.presetSteps.add(step) }
            }
        addPresetButton("★") { toggleFavorite() }
        column.addView(presetButtons)
        preset = TextView(this)
        column.addView(preset)

        preview = PreviewView(this)
        column.addView(preview, LinearLayout.LayoutParams(LinearLayout.LayoutParams.MATCH_PARENT, dp(PREVIEW_DP)))

        status = TextView(this)
        column.addView(status)

        column.addView(Button(this).apply {
            text = "Скопировать отчёт"
            setOnClickListener { copyReport() }
        })
        results = TextView(this).apply { setTextIsSelectable(true) }
        column.addView(results)

        return ScrollView(this).apply {
            isFillViewport = true
            addView(column)
            setOnApplyWindowInsetsListener { view, insets ->
                val bars = insets.getInsets(
                    WindowInsets.Type.systemBars() or
                        WindowInsets.Type.displayCutout() or
                        WindowInsets.Type.ime(),
                )
                view.setPadding(bars.left, bars.top, bars.right, bars.bottom)
                WindowInsets.CONSUMED
            }
        }
    }

    private fun radioGroup(titles: List<String>) = RadioGroup(this).apply {
        titles.forEachIndexed { index, title ->
            addView(RadioButton(context).apply {
                id = index + 1
                text = title
            })
        }
        check(1)
    }

    private fun checkBox(title: String, key: String, apply: (Boolean) -> Unit) = CheckBox(this).apply {
        text = title
        isChecked = preferences.getBoolean(key, true)
        apply(isChecked)
        setOnCheckedChangeListener { _, checked ->
            preferences.edit().putBoolean(key, checked).apply()
            apply(checked)
        }
    }

    private fun addPresetButton(title: String, action: () -> Unit) {
        val button = Button(this).apply {
            text = title
            setOnClickListener { action() }
        }
        presetButtons.addView(
            button,
            LinearLayout.LayoutParams(0, LinearLayout.LayoutParams.WRAP_CONTENT, if (title.length > 1) 2f else 1f),
        )
    }

    private fun favorites(): Set<String> = preferences.getStringSet(KEY_FAVORITES, null).orEmpty()

    private fun toggleFavorite() {
        val name = ProbeState.snapshot?.preset ?: return
        val current = favorites()
        preferences.edit()
            .putStringSet(KEY_FAVORITES, if (name in current) current - name else current + name)
            .apply()
    }

    private fun onToggle() {
        if (ProbeState.running) {
            ProbeService.stop(this)
            return
        }

        val address = host.text.toString().trim()
        if (address.isNotEmpty() && WallSender.parse(address) == null) {
            host.error = "Нужен IPv4-адрес, например 192.168.1.50"
            return
        }
        preferences.edit().putString(KEY_HOST, address).apply()

        if (checkSelfPermission(Manifest.permission.RECORD_AUDIO) != PackageManager.PERMISSION_GRANTED) {
            requestPermissions(
                arrayOf(Manifest.permission.RECORD_AUDIO, Manifest.permission.POST_NOTIFICATIONS),
                REQUEST_PERMISSIONS,
            )
            return
        }
        begin()
    }

    private fun begin() {
        if (selectedKind() == SourceKind.PLAYBACK) {
            // Сразу просим весь экран: «одно приложение» может отрезать звук плеера.
            val intent = getSystemService(MediaProjectionManager::class.java)
                .createScreenCaptureIntent(MediaProjectionConfig.createConfigForDefaultDisplay())
            @Suppress("DEPRECATION")
            startActivityForResult(intent, REQUEST_PROJECTION)
        } else {
            startProbe(null)
        }
    }

    private fun startProbe(consent: Intent?) {
        ProbeState.error = null
        ProbeService.start(
            this,
            selectedKind(),
            Picture.entries[pictures.checkedRadioButtonId - 1],
            host.text.toString().trim(),
            label.text.toString().trim(),
            consent,
        )
    }

    override fun onRequestPermissionsResult(code: Int, permissions: Array<out String>, grants: IntArray) {
        super.onRequestPermissionsResult(code, permissions, grants)
        if (code != REQUEST_PERMISSIONS) return
        if (checkSelfPermission(Manifest.permission.RECORD_AUDIO) == PackageManager.PERMISSION_GRANTED) {
            begin()
        } else {
            ProbeState.error = "Без разрешения на микрофон Android не отдаёт звук ни одному источнику"
        }
    }

    @Deprecated("Без AndroidX другого способа нет")
    override fun onActivityResult(requestCode: Int, resultCode: Int, data: Intent?) {
        @Suppress("DEPRECATION")
        super.onActivityResult(requestCode, resultCode, data)
        if (requestCode != REQUEST_PROJECTION) return
        if (resultCode == RESULT_OK && data != null) {
            startProbe(data)
        } else {
            ProbeState.error = "Захват не разрешён"
        }
    }

    private fun showState() {
        preview.invalidate()
        val running = ProbeState.running
        if (running != pipReady) updatePip(running)
        if (isInPictureInPictureMode) return

        toggle.show(if (running) "Стоп" else "Старт")
        for (i in 0 until sources.childCount) sources.getChildAt(i).isEnabled = !running
        for (i in 0 until pictures.childCount) pictures.getChildAt(i).isEnabled = !running
        host.isEnabled = !running
        label.isEnabled = !running

        val snapshot = ProbeState.snapshot
        val name = snapshot?.preset
        presetButtons.visibility = if (running && name != null) View.VISIBLE else View.GONE
        preset.visibility = if (name != null) View.VISIBLE else View.GONE
        if (name != null) preset.show(if (name in favorites()) "★ $name" else name)

        val music = getSystemService(AudioManager::class.java).isMusicActive
        status.show(buildString {
            append("Музыка по данным системы: ").append(if (music) "играет" else "нет")
            if (snapshot != null) {
                append("\nСейчас: ").append(snapshot.lastSecond)
                append("\nВсего: ").append(snapshot.total)
                snapshot.networkError?.let { append("\nСеть: ").append(it) }
            }
            ProbeState.error?.let { append("\nОшибка: ").append(it) }
        })
        results.show(ProbeState.results().joinToString("\n\n"))
    }

    /** Лишний setText 30 раз в секунду сбивал бы выделение и раскладку. */
    private fun TextView.show(value: String) {
        if (text.toString() != value) text = value
    }

    private fun copyReport() {
        val lines = ProbeState.results()
        val favorites = favorites().sorted()
        if (lines.isEmpty() && favorites.isEmpty()) {
            Toast.makeText(this, "Сначала запусти и останови хотя бы один замер", Toast.LENGTH_SHORT).show()
            return
        }
        val report = "${Build.MODEL}, Android ${Build.VERSION.RELEASE} (${Build.DISPLAY})\n" +
            lines.joinToString("\n") +
            if (favorites.isEmpty()) "" else favorites.joinToString("\n", "\nИзбранное:\n")
        getSystemService(ClipboardManager::class.java)
            .setPrimaryClip(ClipData.newPlainText("Milk Probe", report))
    }

    private fun selectedKind(): SourceKind = SourceKind.entries[sources.checkedRadioButtonId - 1]

    private fun dp(value: Int): Int = (value * resources.displayMetrics.density).toInt()

    private companion object {
        const val DEFAULT_HOST = "192.168.3.19"
        const val KEY_HOST = "host"
        const val PREVIEW_DP = 420
        const val KEY_MIRROR = "mirror"
        const val KEY_AUTO = "auto"
        const val KEY_FAVORITES = "favorites"
        const val KEY_BRIGHTNESS = "brightness"
        const val REQUEST_PERMISSIONS = 1
        const val REQUEST_PROJECTION = 2
    }
}
