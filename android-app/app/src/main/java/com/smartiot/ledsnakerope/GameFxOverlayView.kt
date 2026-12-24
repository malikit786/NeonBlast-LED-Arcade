package com.smartiot.ledsnakerope

import android.content.Context
import android.graphics.*
import android.os.SystemClock
import android.util.AttributeSet
import android.view.View
import kotlin.math.cos
import kotlin.math.min
import kotlin.math.sin
import kotlin.random.Random

/**
 * Full-screen transparent Arcade FX overlay:
 * - Red danger flash & floating "MISMATCH! +1 PIXEL" badge on wrong shot
 * - Crisp "+MATCH!" / "BOOM!" pop text on hit
 * - Confetti particle burst & golden "WAVE CLEAR!" banner on wave win
 */
class GameFxOverlayView @JvmOverloads constructor(
    context: Context,
    attrs: AttributeSet? = null
) : View(context, attrs) {

    private data class Particle(
        var x: Float,
        var y: Float,
        var vx: Float,
        var vy: Float,
        val size: Float,
        val color: Int
    )

    private var flashColor = 0
    private var flashStartMs = 0L
    private var flashDurMs = 0L

    private var bannerText = ""
    private var bannerSub = ""
    private var bannerColor = Color.WHITE
    private var bannerStartMs = 0L
    private var bannerDurMs = 0L

    private val particles = mutableListOf<Particle>()
    private var particleStartMs = 0L
    private val particleDurMs = 1100L

    private val borderPaint = Paint(Paint.ANTI_ALIAS_FLAG).apply { style = Paint.Style.STROKE }
    private val fillPaint = Paint(Paint.ANTI_ALIAS_FLAG).apply { style = Paint.Style.FILL }
    private val textPaint = Paint(Paint.ANTI_ALIAS_FLAG).apply {
        textAlign = Paint.Align.CENTER
        typeface = Typeface.create(Typeface.DEFAULT, Typeface.BOLD)
    }
    private val subPaint = Paint(Paint.ANTI_ALIAS_FLAG).apply {
        textAlign = Paint.Align.CENTER
        typeface = Typeface.create(Typeface.DEFAULT, Typeface.BOLD)
    }

    fun triggerMiss() {
        val now = SystemClock.uptimeMillis()
        flashColor = Color.parseColor("#FF1A3C")
        flashStartMs = now
        flashDurMs = 420L
        bannerText = "❌ WRONG COLOR!"
        bannerSub = "+1 EXTRA PIXEL ADDED"
        bannerColor = Color.parseColor("#FF4D6A")
        bannerStartMs = now
        bannerDurMs = 750L
        postInvalidateOnAnimation()
    }

    fun triggerHit(isBomb: Boolean = false) {
        val now = SystemClock.uptimeMillis()
        flashColor = if (isBomb) Color.parseColor("#FF9900") else Color.parseColor("#22C55E")
        flashStartMs = now
        flashDurMs = if (isBomb) 360L else 180L
        bannerText = if (isBomb) "💥 BOMB BLAST!" else "✨ MATCH!"
        bannerSub = ""
        bannerColor = if (isBomb) Color.parseColor("#FACC15") else Color.parseColor("#4ADE80")
        bannerStartMs = now
        bannerDurMs = if (isBomb) 650L else 380L
        if (isBomb) spawnBurst(26)
        postInvalidateOnAnimation()
    }

    fun triggerWaveClear(waveNum: Int) {
        val now = SystemClock.uptimeMillis()
        flashColor = Color.parseColor("#16C667")
        flashStartMs = now
        flashDurMs = 600L
        bannerText = "🏆 WAVE $waveNum CLEAR!"
        bannerSub = "GET READY FOR NEXT WAVE"
        bannerColor = Color.parseColor("#FACC15")
        bannerStartMs = now
        bannerDurMs = 1350L
        spawnBurst(48)
        postInvalidateOnAnimation()
    }

    private fun spawnBurst(count: Int) {
        particles.clear()
        val cx = (if (width > 0) width else 800) / 2f
        val cy = (if (height > 0) height else 400) * 0.42f
        val palette = intArrayOf(
            Color.parseColor("#00E64D"),
            Color.parseColor("#FACC15"),
            Color.parseColor("#38BDF8"),
            Color.parseColor("#FF2AA5"),
            Color.parseColor("#FF6600"),
            Color.WHITE
        )
        for (i in 0 until count) {
            val angle = Random.nextFloat() * (Math.PI.toFloat() * 2f)
            val speed = 6f + Random.nextFloat() * 14f
            particles.add(
                Particle(
                    x = cx,
                    y = cy,
                    vx = cos(angle) * speed,
                    vy = sin(angle) * speed - 4f,
                    size = 7f + Random.nextFloat() * 10f,
                    color = palette[i % palette.size]
                )
            )
        }
        particleStartMs = SystemClock.uptimeMillis()
    }

    override fun onDraw(canvas: Canvas) {
        super.onDraw(canvas)
        val now = SystemClock.uptimeMillis()
        var keepAnimating = false

        // 1. Edge Glow Flash
        if (flashStartMs > 0L) {
            val elapsed = now - flashStartMs
            if (elapsed < flashDurMs) {
                val t = 1f - (elapsed.toFloat() / flashDurMs.toFloat())
                val alpha = (t * 165f).toInt().coerceIn(0, 255)
                borderPaint.color = (flashColor and 0x00FFFFFF) or (alpha shl 24)
                borderPaint.strokeWidth = min(width, height) * 0.045f
                canvas.drawRect(0f, 0f, width.toFloat(), height.toFloat(), borderPaint)
                keepAnimating = true
            } else {
                flashStartMs = 0L
            }
        }

        // 2. Confetti / Sparkle Particles
        if (particleStartMs > 0L && particles.isNotEmpty()) {
            val elapsed = now - particleStartMs
            if (elapsed < particleDurMs) {
                val t = 1f - (elapsed.toFloat() / particleDurMs.toFloat())
                val alpha = (t * 255f).toInt().coerceIn(0, 255)
                for (p in particles) {
                    p.x += p.vx
                    p.y += p.vy
                    p.vy += 0.35f
                    fillPaint.color = (p.color and 0x00FFFFFF) or (alpha shl 24)
                    canvas.drawCircle(p.x, p.y, p.size * (0.4f + 0.6f * t), fillPaint)
                }
                keepAnimating = true
            } else {
                particles.clear()
                particleStartMs = 0L
            }
        }

        // 3. Floating Pop-Up Banner
        if (bannerStartMs > 0L && bannerText.isNotEmpty()) {
            val elapsed = now - bannerStartMs
            if (elapsed < bannerDurMs) {
                val progress = elapsed.toFloat() / bannerDurMs.toFloat()
                val alpha = if (progress > 0.7f) {
                    ((1f - (progress - 0.7f) / 0.3f) * 255f).toInt().coerceIn(0, 255)
                } else 255
                val rise = progress * (height * 0.08f)
                val cx = width / 2f
                val cy = height * 0.42f - rise

                textPaint.textSize = min(width, height) * 0.095f
                textPaint.color = (bannerColor and 0x00FFFFFF) or (alpha shl 24)
                textPaint.setShadowLayer(12f, 0f, 4f, (alpha shl 24))
                canvas.drawText(bannerText, cx, cy, textPaint)

                if (bannerSub.isNotEmpty()) {
                    subPaint.textSize = min(width, height) * 0.045f
                    subPaint.color = (0x00FFFFFF) or (alpha shl 24)
                    subPaint.setShadowLayer(8f, 0f, 2f, (alpha shl 24))
                    canvas.drawText(bannerSub, cx, cy + textPaint.textSize * 0.65f, subPaint)
                }
                keepAnimating = true
            } else {
                bannerStartMs = 0L
            }
        }

        if (keepAnimating) postInvalidateOnAnimation()
    }
}
