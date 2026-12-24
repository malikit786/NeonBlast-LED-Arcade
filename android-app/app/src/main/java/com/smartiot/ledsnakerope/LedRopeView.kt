package com.smartiot.ledsnakerope

import android.content.Context
import android.graphics.Canvas
import android.graphics.Color
import android.graphics.Paint
import android.graphics.RectF
import android.util.AttributeSet
import android.view.View

class LedRopeView @JvmOverloads constructor(
    context: Context,
    attrs: AttributeSet? = null
) : View(context, attrs) {

    private var pixels: List<Int> = List(24) { Color.parseColor("#181E2E") }
    private val bgPaint = Paint(Paint.ANTI_ALIAS_FLAG).apply {
        color = Color.parseColor("#0A0D16")
        style = Paint.Style.FILL
    }
    private val borderPaint = Paint(Paint.ANTI_ALIAS_FLAG).apply {
        color = Color.parseColor("#25304A")
        style = Paint.Style.STROKE
        strokeWidth = 3f
    }
    private val glowPaint = Paint(Paint.ANTI_ALIAS_FLAG).apply { style = Paint.Style.FILL }
    private val corePaint = Paint(Paint.ANTI_ALIAS_FLAG).apply { style = Paint.Style.FILL }
    private val rect = RectF()
    private val ledRect = RectF()

    fun setPixels(newPixels: List<Int>) {
        if (newPixels.isNotEmpty()) {
            pixels = newPixels
            invalidate()
        }
    }

    override fun onDraw(canvas: Canvas) {
        super.onDraw(canvas)
        val pad = 10f
        rect.set(2f, 2f, width - 2f, height - 2f)
        canvas.drawRoundRect(rect, 24f, 24f, bgPaint)
        canvas.drawRoundRect(rect, 24f, 24f, borderPaint)

        val count = pixels.size.coerceAtLeast(1)
        val availW = (width - pad * 2).coerceAtLeast(10f)
        val gap = 4f
        val cellW = ((availW - gap * (count - 1)) / count).coerceAtLeast(4f)
        val cy = height / 2f
        val ledH = (height * 0.48f).coerceAtLeast(16f)

        for (i in 0 until count) {
            val col = pixels[i]
            val x = pad + i * (cellW + gap)
            val isLit = (col and 0xFFFFFF) != 0x181E2E && (col and 0xFFFFFF) != 0x000000

            if (isLit) {
                glowPaint.color = (col and 0x00FFFFFF) or 0x44000000
                ledRect.set(x - 3f, cy - ledH / 2f - 5f, x + cellW + 3f, cy + ledH / 2f + 5f)
                canvas.drawRoundRect(ledRect, 10f, 10f, glowPaint)
            }

            corePaint.color = if (isLit) (col or 0xFF000000.toInt()) else Color.parseColor("#1C2336")
            ledRect.set(x, cy - ledH / 2f, x + cellW, cy + ledH / 2f)
            canvas.drawRoundRect(ledRect, 6f, 6f, corePaint)
        }
    }
}
