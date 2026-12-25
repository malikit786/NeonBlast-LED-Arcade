package com.smartiot.ledsnakerope

import android.Manifest
import android.animation.ObjectAnimator
import android.content.Context
import android.content.pm.PackageManager
import android.graphics.Color
import android.graphics.Typeface
import android.graphics.drawable.GradientDrawable
import android.media.AudioManager
import android.media.ToneGenerator
import android.os.Build
import android.os.Bundle
import android.os.VibrationEffect
import android.os.Vibrator
import android.os.VibratorManager
import android.text.InputType
import android.util.TypedValue
import android.view.Gravity
import android.view.View
import android.view.WindowInsets
import android.view.WindowInsetsController
import android.view.WindowManager
import android.widget.*
import androidx.activity.result.contract.ActivityResultContracts
import androidx.appcompat.app.AlertDialog
import androidx.appcompat.app.AppCompatActivity
import androidx.core.content.ContextCompat
import androidx.core.widget.TextViewCompat

class MainActivity : AppCompatActivity() {

    private lateinit var transport: DeviceTransport
    private lateinit var ledRopeView: LedRopeView
    private lateinit var tvConnBadge: TextView
    private lateinit var tvState: TextView
    private lateinit var tvWave: TextView
    private lateinit var tvScore: TextView
    private lateinit var tvLeft: TextView
    private lateinit var arcadeDeck: LinearLayout
    private lateinit var btnSoundToggle: Button
    private lateinit var consoleBodyView: View
    private lateinit var fxOverlay: GameFxOverlayView
    private lateinit var gameOverOverlay: FrameLayout
    private lateinit var tvOverStats: TextView

    private var cfg = GameConfig()
    private var soundEnabled = true
    private var vibrationEnabled = true
    private var toneGen: ToneGenerator? = null
    private var lastHandledEventSeq = -1L
    private var lastGameStateStr = ""

    private val prefs by lazy { getSharedPreferences("ledsnake_app", Context.MODE_PRIVATE) }

    private val blePermLauncher = registerForActivityResult(
        ActivityResultContracts.RequestMultiplePermissions()
    ) { results ->
        if (results.values.all { it }) {
            transport.scanAndConnectBle()
        } else {
            toast("Bluetooth permission needed for BLE connect")
        }
    }

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        window.addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON)
        vibrationEnabled = prefs.getBoolean("vibration_enabled", true)
        try { toneGen = ToneGenerator(AudioManager.STREAM_MUSIC, 85) } catch (_: Exception) {}

        transport = DeviceTransport(
            context = this,
            onConnectionChanged = { mode, detail, connected ->
                tvConnBadge.text = if (connected) "● $mode: $detail" else "○ $mode: $detail"
                tvConnBadge.setTextColor(
                    if (connected) Color.parseColor("#4ADE80") else Color.parseColor("#F59E0B")
                )
            },
            onStatusUpdate = { st ->
                tvState.text = st.state
                tvWave.text = if (st.endless) "ENDLESS" else "W${st.wave}"
                tvScore.text = "PTS ${st.score}  |  BEST ${st.best}"
                tvLeft.text = "${st.left} LED"
                if (st.strip.isNotEmpty()) ledRopeView.setPixels(st.strip)
                handleGameFeedback(st)
            },
            onConfigLoaded = { loaded ->
                cfg = loaded
                rebuildArcadeDeck()
            },
            onToast = { msg -> toast(msg) }
        )

        setContentView(buildLandscapeConsoleUi())
        enableImmersiveFullscreen()
        rebuildArcadeDeck()

        val lastIp = prefs.getString("last_ip", "") ?: ""
        if (lastIp.isNotEmpty()) {
            transport.connectWifi(lastIp)
        }
    }

    override fun onWindowFocusChanged(hasFocus: Boolean) {
        super.onWindowFocusChanged(hasFocus)
        if (hasFocus) enableImmersiveFullscreen()
    }

    private fun enableImmersiveFullscreen() {
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.R) {
            window.insetsController?.let { ctrl ->
                ctrl.hide(WindowInsets.Type.statusBars() or WindowInsets.Type.navigationBars())
                ctrl.systemBarsBehavior = WindowInsetsController.BEHAVIOR_SHOW_TRANSIENT_BARS_BY_SWIPE
            }
        } else {
            @Suppress("DEPRECATION")
            window.decorView.systemUiVisibility = (
                View.SYSTEM_UI_FLAG_IMMERSIVE_STICKY
                    or View.SYSTEM_UI_FLAG_FULLSCREEN
                    or View.SYSTEM_UI_FLAG_HIDE_NAVIGATION
                    or View.SYSTEM_UI_FLAG_LAYOUT_STABLE
                    or View.SYSTEM_UI_FLAG_LAYOUT_FULLSCREEN
                    or View.SYSTEM_UI_FLAG_LAYOUT_HIDE_NAVIGATION
            )
        }
    }

    private fun dp(v: Int): Int = (v * resources.displayMetrics.density).toInt()

    private fun consoleSurface(fillHex: String, strokeHex: String, radiusDp: Int): GradientDrawable {
        return GradientDrawable().apply {
            setColor(Color.parseColor(fillHex))
            setStroke(dp(1), Color.parseColor(strokeHex))
            cornerRadius = dp(radiusDp).toFloat()
        }
    }

    private fun miniConsoleBtn(label: String, bgHex: String, onClick: () -> Unit): Button {
        return Button(this).apply {
            text = label
            isAllCaps = false
            setTextColor(Color.WHITE)
            typeface = Typeface.DEFAULT_BOLD
            minWidth = 0
            minimumWidth = 0
            minHeight = 0
            minimumHeight = 0
            maxLines = 1
            TextViewCompat.setAutoSizeTextTypeUniformWithConfiguration(
                this, 9, 13, 1, TypedValue.COMPLEX_UNIT_SP
            )
            background = GradientDrawable().apply {
                setColor(Color.parseColor(bgHex))
                setStroke(dp(1), Color.parseColor("#3B4764"))
                cornerRadius = dp(10).toFloat()
            }
            setPadding(dp(8), dp(2), dp(8), dp(2))
            setOnClickListener { onClick() }
        }
    }

    /**
     * Strictly proportional 3-tier Landscape Handheld Arcade Console:
     *   Tier 1 (weight 0.15): Compact Console Control Bar (Title/Status + Start/Test/SFX/Connect/Settings)
     *   Tier 2 (weight 0.21): Recessed Glowing LED Rope Visor + Inline Telemetry HUD
     *   Tier 3 (weight 0.64): Ergonomic Arcade Fightstick Button Deck (3/4/5 round 3D Sanwa buttons)
     * Because every tier uses exact vertical weights and every button is a self-fitting circle,
     * the layout looks identical and never overflows on ANY Android phone size or ratio!
     */
    private fun buildLandscapeConsoleUi(): View {
        val rootStack = FrameLayout(this).apply {
            setBackgroundColor(Color.parseColor("#070A12"))
        }

        val outerFrame = LinearLayout(this).apply {
            orientation = LinearLayout.VERTICAL
            setPadding(dp(10), dp(8), dp(10), dp(8))
            layoutParams = FrameLayout.LayoutParams(
                FrameLayout.LayoutParams.MATCH_PARENT,
                FrameLayout.LayoutParams.MATCH_PARENT
            )
        }
        rootStack.addView(outerFrame)

        val consoleBody = LinearLayout(this).apply {
            orientation = LinearLayout.VERTICAL
            background = GradientDrawable(
                GradientDrawable.Orientation.TOP_BOTTOM,
                intArrayOf(Color.parseColor("#161D2F"), Color.parseColor("#0D121F"))
            ).apply {
                setStroke(dp(2), Color.parseColor("#2A3550"))
                cornerRadius = dp(20).toFloat()
            }
            setPadding(dp(12), dp(8), dp(12), dp(10))
            layoutParams = LinearLayout.LayoutParams(
                LinearLayout.LayoutParams.MATCH_PARENT,
                LinearLayout.LayoutParams.MATCH_PARENT
            )
        }
        consoleBodyView = consoleBody
        outerFrame.addView(consoleBody)

        // ==================== TIER 1: TOP CONSOLE BAR (15%) ====================
        val topBar = LinearLayout(this).apply {
            orientation = LinearLayout.HORIZONTAL
            gravity = Gravity.CENTER_VERTICAL
            layoutParams = LinearLayout.LayoutParams(
                LinearLayout.LayoutParams.MATCH_PARENT, 0, 0.15f
            )
        }

        val brandBox = LinearLayout(this).apply {
            orientation = LinearLayout.VERTICAL
            gravity = Gravity.CENTER_VERTICAL
            layoutParams = LinearLayout.LayoutParams(0, LinearLayout.LayoutParams.MATCH_PARENT, 1.55f)
        }
        brandBox.addView(TextView(this).apply {
            text = "⚡ NEONBLAST ARCADE"
            setTextColor(Color.WHITE)
            typeface = Typeface.DEFAULT_BOLD
            maxLines = 1
            TextViewCompat.setAutoSizeTextTypeUniformWithConfiguration(
                this, 10, 16, 1, TypedValue.COMPLEX_UNIT_SP
            )
        })
        tvConnBadge = TextView(this).apply {
            text = "○ Offline — Tap Connect"
            setTextColor(Color.parseColor("#F59E0B"))
            typeface = Typeface.DEFAULT_BOLD
            maxLines = 1
            TextViewCompat.setAutoSizeTextTypeUniformWithConfiguration(
                this, 8, 11, 1, TypedValue.COMPLEX_UNIT_SP
            )
        }
        brandBox.addView(tvConnBadge)
        topBar.addView(brandBox)

        val ctrlRow = LinearLayout(this).apply {
            orientation = LinearLayout.HORIZONTAL
            gravity = Gravity.CENTER_VERTICAL
            layoutParams = LinearLayout.LayoutParams(0, LinearLayout.LayoutParams.MATCH_PARENT, 2.45f)
        }
        fun addCtrl(btn: Button, w: Float, marginEndDp: Int = 6) {
            btn.layoutParams = LinearLayout.LayoutParams(
                0, LinearLayout.LayoutParams.MATCH_PARENT, w
            ).apply {
                topMargin = dp(2); bottomMargin = dp(2)
                marginEnd = dp(marginEndDp)
            }
            ctrlRow.addView(btn)
        }

        addCtrl(miniConsoleBtn("▶ START", "#16A34A") {
            vibrateClick(55)
            playTone(ToneGenerator.TONE_PROP_BEEP, 80)
            transport.sendStart()
        }, 1.15f)
        addCtrl(miniConsoleBtn("🌈 TEST", "#25304A") {
            vibrateClick(35)
            transport.sendTestStrip()
        }, 0.9f)
        btnSoundToggle = miniConsoleBtn("🔊 SFX", "#25304A") {
            soundEnabled = !soundEnabled
            btnSoundToggle.text = if (soundEnabled) "🔊 SFX" else "🔇 OFF"
        }
        addCtrl(btnSoundToggle, 0.85f)
        addCtrl(miniConsoleBtn("📡 LINK", "#1FA3EC") { showConnectDialog() }, 0.95f)
        addCtrl(miniConsoleBtn("⚙", "#25304A") { showSettingsDialog() }, 0.55f, 0)

        topBar.addView(ctrlRow)
        consoleBody.addView(topBar)

        // ==================== TIER 2: LIVE LED ROPE VISOR (21%) ====================
        val visor = LinearLayout(this).apply {
            orientation = LinearLayout.VERTICAL
            background = consoleSurface("#090D16", "#232E47", 14)
            setPadding(dp(10), dp(4), dp(10), dp(4))
            layoutParams = LinearLayout.LayoutParams(
                LinearLayout.LayoutParams.MATCH_PARENT, 0, 0.21f
            ).apply { topMargin = dp(6); bottomMargin = dp(6) }
        }

        val hudBar = LinearLayout(this).apply {
            orientation = LinearLayout.HORIZONTAL
            gravity = Gravity.CENTER_VERTICAL
            layoutParams = LinearLayout.LayoutParams(
                LinearLayout.LayoutParams.MATCH_PARENT, 0, 0.40f
            )
        }
        tvState = hudText("IDLE", "#4ADE80", Gravity.START, 1.0f)
        tvWave = hudText("W1", "#38BDF8", Gravity.CENTER, 0.8f)
        tvScore = hudText("PTS 0  |  BEST 0", "#FACC15", Gravity.CENTER, 1.6f)
        tvLeft = hudText("0 LED", "#E2E8F0", Gravity.END, 0.9f)
        hudBar.addView(tvState)
        hudBar.addView(tvWave)
        hudBar.addView(tvScore)
        hudBar.addView(tvLeft)
        visor.addView(hudBar)

        ledRopeView = LedRopeView(this).apply {
            layoutParams = LinearLayout.LayoutParams(
                LinearLayout.LayoutParams.MATCH_PARENT, 0, 0.60f
            )
        }
        visor.addView(ledRopeView)
        consoleBody.addView(visor)

        // ==================== TIER 3: ARCADE GAMEPAD BUTTON DECK (64%) ====================
        val deckShell = FrameLayout(this).apply {
            background = consoleSurface("#0B101C", "#24304B", 18)
            setPadding(dp(10), dp(6), dp(10), dp(6))
            layoutParams = LinearLayout.LayoutParams(
                LinearLayout.LayoutParams.MATCH_PARENT, 0, 0.64f
            )
        }

        arcadeDeck = LinearLayout(this).apply {
            orientation = LinearLayout.HORIZONTAL
            gravity = Gravity.CENTER
            layoutParams = FrameLayout.LayoutParams(
                FrameLayout.LayoutParams.MATCH_PARENT,
                FrameLayout.LayoutParams.MATCH_PARENT
            )
        }
        deckShell.addView(arcadeDeck)
        consoleBody.addView(deckShell)

        // ==================== FULLSCREEN FX OVERLAY (NON-BLOCKING) ====================
        fxOverlay = GameFxOverlayView(this).apply {
            isClickable = false
            isFocusable = false
            layoutParams = FrameLayout.LayoutParams(
                FrameLayout.LayoutParams.MATCH_PARENT,
                FrameLayout.LayoutParams.MATCH_PARENT
            )
        }
        rootStack.addView(fxOverlay)

        // ==================== ANIMATED GAME OVER OVERLAY CARD ====================
        gameOverOverlay = FrameLayout(this).apply {
            setBackgroundColor(0xCC060912.toInt())
            visibility = View.GONE
            isClickable = true
            layoutParams = FrameLayout.LayoutParams(
                FrameLayout.LayoutParams.MATCH_PARENT,
                FrameLayout.LayoutParams.MATCH_PARENT
            )
        }
        val overCard = LinearLayout(this).apply {
            orientation = LinearLayout.VERTICAL
            gravity = Gravity.CENTER
            background = GradientDrawable(
                GradientDrawable.Orientation.TOP_BOTTOM,
                intArrayOf(Color.parseColor("#251120"), Color.parseColor("#130B16"))
            ).apply {
                setStroke(dp(2), Color.parseColor("#FF1A3C"))
                cornerRadius = dp(22).toFloat()
            }
            setPadding(dp(28), dp(18), dp(28), dp(18))
            layoutParams = FrameLayout.LayoutParams(
                FrameLayout.LayoutParams.WRAP_CONTENT,
                FrameLayout.LayoutParams.WRAP_CONTENT,
                Gravity.CENTER
            )
        }
        overCard.addView(TextView(this).apply {
            text = "💀 GAME OVER"
            setTextColor(Color.parseColor("#FF4D6A"))
            textSize = 28f
            typeface = Typeface.DEFAULT_BOLD
            gravity = Gravity.CENTER
        })
        tvOverStats = TextView(this).apply {
            text = "SCORE 0  •  BEST 0  •  WAVE 1"
            setTextColor(Color.parseColor("#FACC15"))
            textSize = 15f
            typeface = Typeface.DEFAULT_BOLD
            gravity = Gravity.CENTER
            setPadding(0, dp(8), 0, dp(14))
        }
        overCard.addView(tvOverStats)

        val overBtns = LinearLayout(this).apply {
            orientation = LinearLayout.HORIZONTAL
            gravity = Gravity.CENTER
        }
        val playAgainBtn = miniConsoleBtn("▶ PLAY AGAIN", "#16A34A") {
            hideGameOverOverlay()
            vibrateClick(55)
            playTone(ToneGenerator.TONE_PROP_BEEP, 90)
            transport.sendStart()
        }.apply {
            layoutParams = LinearLayout.LayoutParams(dp(150), dp(46)).apply { marginEnd = dp(10) }
        }
        val closeOverBtn = miniConsoleBtn("CLOSE", "#334155") {
            hideGameOverOverlay()
        }.apply {
            layoutParams = LinearLayout.LayoutParams(dp(90), dp(46))
        }
        overBtns.addView(playAgainBtn)
        overBtns.addView(closeOverBtn)
        overCard.addView(overBtns)
        gameOverOverlay.addView(overCard)
        rootStack.addView(gameOverOverlay)

        return rootStack
    }

    // ==================== LIVE GAME EVENT ANIMATIONS & FX ====================
    private fun handleGameFeedback(st: GameStatus) {
        val stateUp = st.state.uppercase()
        val isGameOverState = stateUp.contains("OVER")
        val isActivePlay = stateUp.contains("PLAY") || stateUp.contains("READY")

        if (isActivePlay && gameOverOverlay.visibility == View.VISIBLE) {
            hideGameOverOverlay()
        }

        // First packet initializes sequence counter without firing stale FX
        if (lastHandledEventSeq < 0L) {
            lastHandledEventSeq = st.eventSeq
            lastGameStateStr = stateUp
            return
        }

        if (st.eventSeq > lastHandledEventSeq) {
            lastHandledEventSeq = st.eventSeq
            when (st.eventType.uppercase()) {
                "MISS" -> {
                    fxOverlay.triggerMiss()
                    shakeConsole(18f, 260L)
                    vibratePattern(longArrayOf(0, 65, 45, 95))
                    playTone(ToneGenerator.TONE_SUP_ERROR, 180)
                }
                "HIT" -> {
                    fxOverlay.triggerHit(false)
                }
                "BOMB" -> {
                    fxOverlay.triggerHit(true)
                    shakeConsole(12f, 200L)
                    vibratePattern(longArrayOf(0, 45, 35, 70))
                    playTone(ToneGenerator.TONE_PROP_ACK, 130)
                }
                "WAVE" -> {
                    fxOverlay.triggerWaveClear(st.wave)
                    vibratePattern(longArrayOf(0, 50, 45, 50, 45, 110))
                    playTone(ToneGenerator.TONE_PROP_BEEP2, 220)
                }
                "OVER" -> {
                    showGameOverOverlay(st)
                }
            }
        } else if (isGameOverState && !lastGameStateStr.contains("OVER")) {
            // Fallback in case state transitioned to GAME OVER without eventSeq
            showGameOverOverlay(st)
        }
        lastGameStateStr = stateUp
    }

    private fun showGameOverOverlay(st: GameStatus) {
        tvOverStats.text = "SCORE ${st.score}  •  BEST ${st.best}  •  WAVE ${st.wave}"
        if (gameOverOverlay.visibility != View.VISIBLE) {
            gameOverOverlay.alpha = 0f
            gameOverOverlay.scaleX = 0.88f
            gameOverOverlay.scaleY = 0.88f
            gameOverOverlay.visibility = View.VISIBLE
            gameOverOverlay.animate()
                .alpha(1f).scaleX(1f).scaleY(1f)
                .setDuration(240L)
                .start()
            shakeConsole(24f, 380L)
            vibratePattern(longArrayOf(0, 120, 60, 180))
            playTone(ToneGenerator.TONE_CDMA_ABBR_ALERT, 320)
        }
    }

    private fun hideGameOverOverlay() {
        gameOverOverlay.animate()
            .alpha(0f)
            .setDuration(140L)
            .withEndAction { gameOverOverlay.visibility = View.GONE }
            .start()
    }

    private fun shakeConsole(intensityPx: Float, durationMs: Long) {
        ObjectAnimator.ofFloat(
            consoleBodyView, "translationX",
            0f, -intensityPx, intensityPx, -intensityPx * 0.7f, intensityPx * 0.7f, -intensityPx * 0.35f, 0f
        ).apply {
            duration = durationMs
            start()
        }
    }

    private fun vibratePattern(timings: LongArray) {
        if (!vibrationEnabled) return
        try {
            val vib = if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.S) {
                (getSystemService(Context.VIBRATOR_MANAGER_SERVICE) as VibratorManager).defaultVibrator
            } else {
                @Suppress("DEPRECATION")
                getSystemService(Context.VIBRATOR_SERVICE) as Vibrator
            }
            if (!vib.hasVibrator()) return
            if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.O) {
                vib.vibrate(VibrationEffect.createWaveform(timings, -1))
            } else {
                @Suppress("DEPRECATION")
                vib.vibrate(timings, -1)
            }
        } catch (_: Exception) {}
    }

    private fun hudText(initial: String, colorHex: String, grav: Int, weight: Float): TextView {
        return TextView(this).apply {
            text = initial
            setTextColor(Color.parseColor(colorHex))
            typeface = Typeface.DEFAULT_BOLD
            gravity = grav or Gravity.CENTER_VERTICAL
            maxLines = 1
            TextViewCompat.setAutoSizeTextTypeUniformWithConfiguration(
                this, 9, 13, 1, TypedValue.COMPLEX_UNIT_SP
            )
            layoutParams = LinearLayout.LayoutParams(0, LinearLayout.LayoutParams.MATCH_PARENT, weight)
        }
    }

    /**
     * Builds 3, 4, or 5 round 3D Sanwa-style Arcade Push Buttons in a single
     * balanced horizontal fightstick arc. Each cell gets equal weight (1f) and
     * ArcadeButtonView self-scales to min(cellW, cellH), ensuring ZERO clipping
     * and identical proportions across every Android phone!
     */
    private fun rebuildArcadeDeck() {
        arcadeDeck.removeAllViews()
        val count = cfg.numColors.coerceIn(3, 5)

        // Ergonomic fightstick arc vertical offsets (subtle so buttons never clip on small screens)
        val arcOffsetDp: List<Int> = when (count) {
            3 -> listOf(5, -5, 5)
            4 -> listOf(5, -5, -5, 5)
            else -> listOf(6, -2, -6, -2, 6)
        }
        arcadeDeck.clipChildren = false
        arcadeDeck.clipToPadding = false

        for (i in 0 until count) {
            val slot = cfg.colors[i]
            val colInt = try { Color.parseColor(slot.hex) } catch (_: Exception) { Color.BLUE }

            val cell = FrameLayout(this).apply {
                clipChildren = false
                clipToPadding = false
                layoutParams = LinearLayout.LayoutParams(
                    0, LinearLayout.LayoutParams.MATCH_PARENT, 1f
                )
            }

            val btn = ArcadeButtonView(this).apply {
                buttonColor = colInt
                buttonLabel = slot.name
                buttonNumber = i + 1
                translationY = dp(arcOffsetDp[i]).toFloat()
                onPressDown = {
                    vibrateClick(50)
                    playButtonBeep(i)
                    transport.sendButtonPress(i)
                }
                layoutParams = FrameLayout.LayoutParams(
                    FrameLayout.LayoutParams.MATCH_PARENT,
                    FrameLayout.LayoutParams.MATCH_PARENT
                )
            }
            cell.addView(btn)
            arcadeDeck.addView(cell)
        }
    }

    // ==================== CONNECT DIALOG (BLE + WIFI) ====================
    private fun showConnectDialog() {
        val scroll = ScrollView(this)
        val box = LinearLayout(this).apply {
            orientation = LinearLayout.VERTICAL
            setPadding(dp(20), dp(10), dp(20), dp(8))
        }
        scroll.addView(box)

        box.addView(TextView(this).apply {
            text = "Option 1: Bluetooth (BLE) — Direct Connect"
            setTextColor(Color.parseColor("#94A3B8"))
            textSize = 12f
            typeface = Typeface.DEFAULT_BOLD
        })
        val bleBtn = miniConsoleBtn("🔵 Scan & Connect NeonBlast-BLE", "#2563EB") {}
        bleBtn.layoutParams = LinearLayout.LayoutParams(
            LinearLayout.LayoutParams.MATCH_PARENT, dp(42)
        ).apply { topMargin = dp(6); bottomMargin = dp(12) }
        box.addView(bleBtn)

        box.addView(TextView(this).apply {
            text = "Option 2: WiFi (Direct IP or Auto-Find)"
            setTextColor(Color.parseColor("#94A3B8"))
            textSize = 12f
            typeface = Typeface.DEFAULT_BOLD
        })
        val ipEdit = EditText(this).apply {
            hint = "e.g. 192.168.0.110"
            setText(prefs.getString("last_ip", "192.168.0.110"))
            setTextColor(Color.WHITE)
            setHintTextColor(Color.parseColor("#64748B"))
            inputType = InputType.TYPE_CLASS_TEXT
        }
        box.addView(ipEdit)

        val wifiRow = LinearLayout(this).apply {
            orientation = LinearLayout.HORIZONTAL
            layoutParams = LinearLayout.LayoutParams(
                LinearLayout.LayoutParams.MATCH_PARENT, dp(42)
            ).apply { topMargin = dp(8) }
        }
        val autoBtn = miniConsoleBtn("🔍 Auto-Find", "#334155") {}
        autoBtn.layoutParams = LinearLayout.LayoutParams(0, LinearLayout.LayoutParams.MATCH_PARENT, 1f).apply { marginEnd = dp(6) }
        val wifiBtn = miniConsoleBtn("📶 Connect WiFi", "#16A34A") {}
        wifiBtn.layoutParams = LinearLayout.LayoutParams(0, LinearLayout.LayoutParams.MATCH_PARENT, 1.2f)
        wifiRow.addView(autoBtn)
        wifiRow.addView(wifiBtn)
        box.addView(wifiRow)

        val dlg = AlertDialog.Builder(this)
            .setTitle("Connect NeonBlast (ESP32 / ESP8266)")
            .setView(scroll)
            .setNegativeButton("Close", null)
            .create()

        bleBtn.setOnClickListener {
            dlg.dismiss()
            requestBleAndConnect()
        }
        autoBtn.setOnClickListener {
            toast("Searching for NeonBlast on WiFi...")
            transport.startWifiAutoDiscover { foundIp ->
                ipEdit.setText(foundIp)
                prefs.edit().putString("last_ip", foundIp).apply()
                toast("Found NeonBlast at $foundIp!")
                dlg.dismiss()
                transport.connectWifi(foundIp)
            }
        }
        wifiBtn.setOnClickListener {
            val host = ipEdit.text.toString().trim()
            prefs.edit().putString("last_ip", host).apply()
            dlg.dismiss()
            transport.connectWifi(host)
        }
        dlg.show()
    }

    private fun requestBleAndConnect() {
        val needed = if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.S) {
            arrayOf(Manifest.permission.BLUETOOTH_SCAN, Manifest.permission.BLUETOOTH_CONNECT)
        } else {
            arrayOf(Manifest.permission.ACCESS_FINE_LOCATION)
        }
        val missing = needed.filter {
            ContextCompat.checkSelfPermission(this, it) != PackageManager.PERMISSION_GRANTED
        }
        if (missing.isEmpty()) {
            transport.scanAndConnectBle()
        } else {
            blePermLauncher.launch(missing.toTypedArray())
        }
    }

    // ==================== LIVE SETTINGS DIALOG ====================
    private fun showSettingsDialog() {
        val scroll = ScrollView(this)
        val box = LinearLayout(this).apply {
            orientation = LinearLayout.VERTICAL
            setPadding(dp(18), dp(10), dp(18), dp(10))
        }
        scroll.addView(box)

        fun lbl(t: String) = TextView(this).apply {
            text = t
            setTextColor(Color.parseColor("#94A3B8"))
            textSize = 12f
            typeface = Typeface.DEFAULT_BOLD
            setPadding(0, dp(10), 0, dp(4))
        }

        box.addView(lbl("Number of Buttons (3 / 4 / 5)"))
        val spCount = Spinner(this).apply {
            adapter = ArrayAdapter(this@MainActivity, android.R.layout.simple_spinner_dropdown_item, listOf("3 Buttons", "4 Buttons", "5 Buttons"))
            setSelection((cfg.numColors - 3).coerceIn(0, 2))
        }
        box.addView(spCount)

        val colorSpinners = mutableListOf<Spinner>()
        val colorNames = ColorPresets.list.map { it.first }
        for (i in 0 until 5) {
            box.addView(lbl("Button ${i + 1} Color"))
            val sp = Spinner(this).apply {
                adapter = ArrayAdapter(this@MainActivity, android.R.layout.simple_spinner_dropdown_item, colorNames)
                val matchIdx = ColorPresets.list.indexOfFirst { it.second.equals(cfg.colors[i].hex, true) }
                setSelection(if (matchIdx >= 0) matchIdx else i)
            }
            colorSpinners.add(sp)
            box.addView(sp)
        }

        box.addView(lbl("Total LEDs on Strip (10 – 300)"))
        val edLeds = EditText(this).apply {
            inputType = InputType.TYPE_CLASS_NUMBER
            setText(cfg.ledCount.toString())
            setTextColor(Color.WHITE)
        }
        box.addView(edLeds)

        val tvBri = lbl("Brightness: ${cfg.brightness} / 255")
        box.addView(tvBri)
        val sbBri = SeekBar(this).apply {
            max = 240
            progress = (cfg.brightness - 15).coerceIn(0, 240)
            setOnSeekBarChangeListener(object : SeekBar.OnSeekBarChangeListener {
                override fun onProgressChanged(s: SeekBar?, p: Int, f: Boolean) {
                    tvBri.text = "Brightness: ${p + 15} / 255"
                }
                override fun onStartTrackingTouch(s: SeekBar?) {}
                override fun onStopTrackingTouch(s: SeekBar?) {}
            })
        }
        box.addView(sbBri)

        box.addView(lbl("Difficulty / Speed Preset"))
        val spDiff = Spinner(this).apply {
            adapter = ArrayAdapter(
                this@MainActivity,
                android.R.layout.simple_spinner_dropdown_item,
                listOf("Keep Current", "👶 Toddler / Kid (380ms, Slow)", "🕹️ Normal Arcade (240ms)", "⚡ Pro Reflex Rush (140ms)")
            )
        }
        box.addView(spDiff)

        box.addView(lbl("Move Speed (50–5000 ms / LED — Higher = Slower)"))
        val edStepMs = EditText(this).apply {
            inputType = InputType.TYPE_CLASS_NUMBER
            setText(cfg.stepMs.toString())
            setTextColor(Color.WHITE)
        }
        box.addView(edStepMs)

        spDiff.onItemSelectedListener = object : AdapterView.OnItemSelectedListener {
            override fun onItemSelected(parent: AdapterView<*>?, view: View?, pos: Int, id: Long) {
                when (pos) {
                    1 -> edStepMs.setText("380")
                    2 -> edStepMs.setText("240")
                    3 -> edStepMs.setText("140")
                }
            }
            override fun onNothingSelected(parent: AdapterView<*>?) {}
        }

        val cbReverse = CheckBox(this).apply {
            text = "Reverse Strip Direction (Last LED at Start)"
            setTextColor(Color.WHITE)
            isChecked = cfg.reverseStrip == 1
        }
        val cbEndless = CheckBox(this).apply {
            text = "Endless Stream Mode"
            setTextColor(Color.WHITE)
            isChecked = cfg.endlessMode == 1
        }
        val cbPower = CheckBox(this).apply {
            text = "Rainbow & Bomb Power-Ups"
            setTextColor(Color.WHITE)
            isChecked = cfg.powerUps == 1
        }
        val cbVibrate = CheckBox(this).apply {
            text = "Button Press Vibration (Haptic)"
            setTextColor(Color.WHITE)
            isChecked = vibrationEnabled
        }
        box.addView(cbReverse)
        box.addView(cbEndless)
        box.addView(cbPower)
        box.addView(cbVibrate)

        AlertDialog.Builder(this)
            .setTitle("Hardware & Game Settings")
            .setView(scroll)
            .setNegativeButton("Cancel", null)
            .setPositiveButton("💾 Save Live") { _, _ ->
                cfg.numColors = spCount.selectedItemPosition + 3
                for (i in 0 until 5) {
                    val preset = ColorPresets.list[colorSpinners[i].selectedItemPosition]
                    cfg.colors[i].name = preset.first
                    cfg.colors[i].hex = preset.second
                }
                cfg.ledCount = (edLeds.text.toString().toIntOrNull() ?: cfg.ledCount).coerceIn(10, 300)
                cfg.brightness = sbBri.progress + 15
                cfg.reverseStrip = if (cbReverse.isChecked) 1 else 0
                cfg.endlessMode = if (cbEndless.isChecked) 1 else 0
                cfg.powerUps = if (cbPower.isChecked) 1 else 0
                vibrationEnabled = cbVibrate.isChecked
                prefs.edit().putBoolean("vibration_enabled", vibrationEnabled).apply()

                when (spDiff.selectedItemPosition) {
                    1 -> { cfg.startLen = 8; cfg.missPenalty = 0; cfg.powerUps = 0 }
                    2 -> { cfg.startLen = 12; cfg.missPenalty = 1; cfg.powerUps = 1 }
                    3 -> { cfg.startLen = 18; cfg.missPenalty = 2; cfg.powerUps = 1 }
                }
                cfg.stepMs = (edStepMs.text.toString().toIntOrNull() ?: cfg.stepMs).coerceIn(50, 5000)

                rebuildArcadeDeck()
                if (transport.isConnected()) {
                    transport.saveConfig(cfg) { ok ->
                        toast(if (ok) "Saved & Applied Live!" else "Save failed")
                    }
                } else {
                    toast("Updated locally — connect device to sync!")
                }
            }
            .show()
    }

    // ==================== HAPTICS & PHONE ARCADE SFX ====================
    private fun vibrateClick(ms: Long) {
        if (!vibrationEnabled) return
        try {
            val vib = if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.S) {
                (getSystemService(Context.VIBRATOR_MANAGER_SERVICE) as VibratorManager).defaultVibrator
            } else {
                @Suppress("DEPRECATION")
                getSystemService(Context.VIBRATOR_SERVICE) as Vibrator
            }
            if (!vib.hasVibrator()) return
            if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.O) {
                val amp = if (vib.hasAmplitudeControl()) 255 else VibrationEffect.DEFAULT_AMPLITUDE
                vib.vibrate(VibrationEffect.createOneShot(ms, amp))
            } else {
                @Suppress("DEPRECATION")
                vib.vibrate(ms)
            }
        } catch (_: Exception) {}
    }

    private fun playButtonBeep(idx: Int) {
        val tones = intArrayOf(
            ToneGenerator.TONE_DTMF_1,
            ToneGenerator.TONE_DTMF_4,
            ToneGenerator.TONE_DTMF_7,
            ToneGenerator.TONE_DTMF_9,
            ToneGenerator.TONE_DTMF_D
        )
        playTone(tones[idx % tones.size], 55)
    }

    private fun playTone(tone: Int, durMs: Int) {
        if (!soundEnabled) return
        try { toneGen?.startTone(tone, durMs) } catch (_: Exception) {}
    }

    private fun toast(msg: String) {
        Toast.makeText(this, msg, Toast.LENGTH_SHORT).show()
    }

    override fun onDestroy() {
        super.onDestroy()
        transport.release()
        try { toneGen?.release() } catch (_: Exception) {}
    }
}
