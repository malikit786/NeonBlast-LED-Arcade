package com.smartiot.ledsnakerope

import android.annotation.SuppressLint
import android.content.Context
import android.graphics.*
import android.os.SystemClock
import android.util.AttributeSet
import android.view.MotionEvent
import android.view.View
import kotlin.math.min

/**
 * Custom 3D Illuminated Sanwa-Style Arcade Push Button.
 * - Pre-cached shaders (zero allocation during taps -> instant 60/120 FPS response)
 * - Guaranteed minimum 110ms visual plunge so even ultra-fast taps ALWAYS show clearly
 * - Crisp expanding neon shockwave ring on every tap
 */
class ArcadeButtonView @JvmOverloads constructor(
    context: Context,
    attrs: AttributeSet? = null
) : View(context, attrs) {

    var buttonColor: Int = Color.parseColor("#0066FF")
        set(value) {
            field = value
            rebuildShaders()
            invalidate()
        }

    var buttonLabel: String = "BLUE"
        set(value) {
            field = value
            invalidate()
        }

    var buttonNumber: Int = 1
        set(value) {
            field = value
            invalidate()
        }

    var onPressDown: (() -> Unit)? = null

    private var isVisuallyPressed = false
    private var fingerDown = false
    private var pressStartMs = 0L
    private var pulseStartMs = 0L
    private val minVisualPressMs = 110L
    private val pulseDurationMs = 200L

    private var cx = 0f
    private var cy = 0f
    private var outerR = 0f

    // Pre-cached shaders for zero-lag instant rendering
    private var idleGlowShader: Shader? = null
    private var pressedGlowShader: Shader? = null
    private var idleDomeShader: Shader? = null
    private var pressedDomeShader: Shader? = null

    private val glowPaint = Paint(Paint.ANTI_ALIAS_FLAG)
    private val bezelPaint = Paint(Paint.ANTI_ALIAS_FLAG)
    private val wellPaint = Paint(Paint.ANTI_ALIAS_FLAG).apply {
        color = Color.parseColor("#080B12")
    }
    private val rimPaint = Paint(Paint.ANTI_ALIAS_FLAG).apply {
        style = Paint.Style.STROKE
    }
    private val shockPaint = Paint(Paint.ANTI_ALIAS_FLAG).apply {
        style = Paint.Style.STROKE
    }
    private val domePaint = Paint(Paint.ANTI_ALIAS_FLAG)
    private val specPaint = Paint(Paint.ANTI_ALIAS_FLAG)
    private val textPaint = Paint(Paint.ANTI_ALIAS_FLAG).apply {
        textAlign = Paint.Align.CENTER
        typeface = Typeface.create(Typeface.DEFAULT, Typeface.BOLD)
    }
    private val subPaint = Paint(Paint.ANTI_ALIAS_FLAG).apply {
        textAlign = Paint.Align.CENTER
        typeface = Typeface.create(Typeface.DEFAULT, Typeface.BOLD)
    }

    private val releaseRunnable = Runnable {
        if (!fingerDown && isVisuallyPressed) {
            isVisuallyPressed = false
            invalidate()
        }
    }

    private fun blendColor(c1: Int, c2: Int, ratio: Float): Int {
        val inv = 1f - ratio
        val r = (Color.red(c1) * inv + Color.red(c2) * ratio).toInt().coerceIn(0, 255)
        val g = (Color.green(c1) * inv + Color.green(c2) * ratio).toInt().coerceIn(0, 255)
        val b = (Color.blue(c1) * inv + Color.blue(c2) * ratio).toInt().coerceIn(0, 255)
        return Color.rgb(r, g, b)
    }

    private fun isLight(color: Int): Boolean {
        val lum = 0.299 * Color.red(color) + 0.587 * Color.green(color) + 0.114 * Color.blue(color)
        return lum > 175
    }

    override fun onSizeChanged(w: Int, h: Int, oldw: Int, oldh: Int) {
        super.onSizeChanged(w, h, oldw, oldh)
        cx = w / 2f
        cy = h / 2f
        outerR = min(w, h) * 0.42f
        rebuildShaders()
    }

    private fun rebuildShaders() {
        if (outerR <= 0f) return

        val idleGlowCol = (buttonColor and 0x00FFFFFF) or 0x48000000
        val pressGlowCol = (blendColor(buttonColor, Color.WHITE, 0.35f) and 0x00FFFFFF) or 0xCC000000.toInt()
        idleGlowShader = RadialGradient(
            cx, cy, outerR * 1.28f,
            intArrayOf(idleGlowCol, 0x00000000),
            floatArrayOf(0.55f, 1.0f),
            Shader.TileMode.CLAMP
        )
        pressedGlowShader = RadialGradient(
            cx, cy, outerR * 1.32f,
            intArrayOf(pressGlowCol, 0x00000000),
            floatArrayOf(0.60f, 1.0f),
            Shader.TileMode.CLAMP
        )

        bezelPaint.shader = LinearGradient(
            cx - outerR, cy - outerR, cx + outerR, cy + outerR,
            intArrayOf(
                Color.parseColor("#3B4764"),
                Color.parseColor("#181E2D"),
                Color.parseColor("#0C101A"),
                Color.parseColor("#2A344D")
            ),
            floatArrayOf(0f, 0.45f, 0.78f, 1f),
            Shader.TileMode.CLAMP
        )

        val domeR = outerR * 0.78f
        val deepCol = blendColor(buttonColor, Color.BLACK, 0.45f)
        idleDomeShader = RadialGradient(
            cx - domeR * 0.22f,
            cy - domeR * 0.28f,
            domeR * 1.15f,
            intArrayOf(blendColor(buttonColor, Color.WHITE, 0.30f), buttonColor, deepCol),
            floatArrayOf(0f, 0.58f, 1f),
            Shader.TileMode.CLAMP
        )
        pressedDomeShader = RadialGradient(
            cx,
            cy,
            domeR * 1.05f,
            intArrayOf(
                blendColor(buttonColor, Color.WHITE, 0.72f),
                blendColor(buttonColor, Color.WHITE, 0.25f),
                buttonColor
            ),
            floatArrayOf(0f, 0.55f, 1f),
            Shader.TileMode.CLAMP
        )

        specPaint.shader = LinearGradient(
            cx, cy - domeR * 0.9f, cx, cy,
            intArrayOf(0x99FFFFFF.toInt(), 0x00FFFFFF),
            null,
            Shader.TileMode.CLAMP
        )
    }

    override fun onDraw(canvas: Canvas) {
        super.onDraw(canvas)
        if (outerR <= 0f) return

        // 1. Outer Neon Halo (flares bright immediately on press!)
        glowPaint.shader = if (isVisuallyPressed) pressedGlowShader else idleGlowShader
        canvas.drawCircle(cx, cy, outerR * (if (isVisuallyPressed) 1.32f else 1.26f), glowPaint)

        // 2. Metallic Arcade Housing Bezel
        canvas.drawCircle(cx, cy, outerR, bezelPaint)

        // 3. Recessed Dark Well
        canvas.drawCircle(cx, cy, outerR * 0.85f, wellPaint)

        // 4. Illuminated Rim Ring inside well
        rimPaint.strokeWidth = outerR * (if (isVisuallyPressed) 0.08f else 0.055f)
        rimPaint.color = if (isVisuallyPressed) Color.WHITE else blendColor(buttonColor, Color.WHITE, 0.25f)
        canvas.drawCircle(cx, cy, outerR * 0.82f, rimPaint)

        // 5. 3D Plunger Dome (snaps inward & down with bright flash!)
        val plungeY = if (isVisuallyPressed) outerR * 0.09f else 0f
        val domeR = outerR * (if (isVisuallyPressed) 0.71f else 0.78f)
        domePaint.shader = if (isVisuallyPressed) pressedDomeShader else idleDomeShader
        canvas.drawCircle(cx, cy + plungeY, domeR, domePaint)

        // 6. Specular Glass Highlight on Upper Dome
        val specRect = RectF(
            cx - domeR * 0.64f,
            cy + plungeY - domeR * 0.80f,
            cx + domeR * 0.64f,
            cy + plungeY - domeR * 0.08f
        )
        canvas.drawOval(specRect, specPaint)

        // 7. Crisp Auto-Scaled Label Inside Dome
        val light = isLight(buttonColor) || isVisuallyPressed
        textPaint.color = if (light && isLight(buttonColor)) Color.parseColor("#0B101D") else Color.WHITE
        textPaint.textSize = domeR * 0.34f
        if (!isLight(buttonColor)) {
            textPaint.setShadowLayer(outerR * 0.07f, 0f, outerR * 0.03f, 0xCC000000.toInt())
        } else {
            textPaint.clearShadowLayer()
        }
        val label = buttonLabel.uppercase().take(7)
        val textY = cy + plungeY + (textPaint.textSize * 0.22f)
        canvas.drawText(label, cx, textY, textPaint)

        subPaint.color = if (isLight(buttonColor)) 0xAA1E293B.toInt() else 0xBBFFFFFF.toInt()
        subPaint.textSize = domeR * 0.17f
        canvas.drawText("BTN $buttonNumber", cx, textY + domeR * 0.30f, subPaint)

        // 8. Expanding Neon Shockwave Ring on Tap
        if (pulseStartMs > 0L) {
            val elapsed = SystemClock.uptimeMillis() - pulseStartMs
            if (elapsed < pulseDurationMs) {
                val t = elapsed.toFloat() / pulseDurationMs.toFloat()
                val ringR = outerR * (0.78f + 0.48f * t)
                val alpha = ((1f - t) * 230f).toInt().coerceIn(0, 255)
                shockPaint.strokeWidth = outerR * (0.09f * (1f - t * 0.6f))
                shockPaint.color = (blendColor(buttonColor, Color.WHITE, 0.55f) and 0x00FFFFFF) or (alpha shl 24)
                canvas.drawCircle(cx, cy, ringR, shockPaint)
                postInvalidateOnAnimation()
            } else {
                pulseStartMs = 0L
            }
        }
    }

    @SuppressLint("ClickableViewAccessibility")
    override fun onTouchEvent(event: MotionEvent): Boolean {
        when (event.actionMasked) {
            MotionEvent.ACTION_DOWN -> {
                removeCallbacks(releaseRunnable)
                fingerDown = true
                isVisuallyPressed = true
                val now = SystemClock.uptimeMillis()
                pressStartMs = now
                pulseStartMs = now
                invalidate()
                onPressDown?.invoke()
                return true
            }
            MotionEvent.ACTION_UP, MotionEvent.ACTION_CANCEL -> {
                fingerDown = false
                val elapsed = SystemClock.uptimeMillis() - pressStartMs
                val remaining = minVisualPressMs - elapsed
                if (remaining > 0L) {
                    postDelayed(releaseRunnable, remaining)
                } else {
                    isVisuallyPressed = false
                    invalidate()
                }
                return true
            }
        }
        return super.onTouchEvent(event)
    }

    override fun onDetachedFromWindow() {
        super.onDetachedFromWindow()
        removeCallbacks(releaseRunnable)
    }
}
