package cz.mistopis.app

import android.content.Context
import android.graphics.*
import android.util.AttributeSet
import android.view.GestureDetector
import android.view.MotionEvent
import android.view.ScaleGestureDetector
import android.view.View
import kotlin.math.hypot
import kotlin.math.max
import kotlin.math.min

class MapView @JvmOverloads constructor(
    context: Context,
    attrs: AttributeSet? = null
) : View(context, attrs) {

    var onMapTap: ((u: Double, v: Double, aspect: Double) -> Unit)? = null
    var onStudyItemSelected: ((GeoItemData?) -> Unit)? = null

    private var mapBitmap: Bitmap? = null
    private var state: QuizStateData? = null
    private var studyItems: List<GeoItemData> = emptyList()
    private var studyQueryFolded: String = ""
    private var studyHeatmap: Boolean = false
    private var selectedStudyItem: GeoItemData? = null

    private var zoom = 1.0f
    private var panX = 0.0f
    private var panY = 0.0f
    private var isScaling = false

    private val density = resources.displayMetrics.density

    private val bgPaint = Paint().apply { color = Color.rgb(227, 232, 240) }
    private val bmpPaint = Paint(Paint.ANTI_ALIAS_FLAG or Paint.FILTER_BITMAP_FLAG)
    private val borderPaint = Paint(Paint.ANTI_ALIAS_FLAG).apply {
        style = Paint.Style.STROKE
        strokeWidth = 1.5f * density
        color = Color.rgb(148, 163, 184)
    }
    private val fillPaint = Paint(Paint.ANTI_ALIAS_FLAG).apply { style = Paint.Style.FILL }
    private val strokePaint = Paint(Paint.ANTI_ALIAS_FLAG).apply {
        style = Paint.Style.STROKE
        strokeCap = Paint.Cap.ROUND
        strokeJoin = Paint.Join.ROUND
    }
    private val dashPaint = Paint(Paint.ANTI_ALIAS_FLAG).apply {
        style = Paint.Style.STROKE
        strokeCap = Paint.Cap.ROUND
        pathEffect = DashPathEffect(floatArrayOf(9f * density, 6f * density), 0f)
    }
    private val textPaint = Paint(Paint.ANTI_ALIAS_FLAG).apply {
        color = Color.WHITE
        typeface = Typeface.create(Typeface.SANS_SERIF, Typeface.BOLD)
        textSize = 13.5f * density
    }
    private val pillShadowPaint = Paint(Paint.ANTI_ALIAS_FLAG).apply {
        color = Color.argb(65, 0, 0, 0)
    }
    private val destRect = RectF()
    private val tmpPath = Path()

    private val scaleDetector = ScaleGestureDetector(
        context,
        object : ScaleGestureDetector.SimpleOnScaleGestureListener() {
            override fun onScaleBegin(detector: ScaleGestureDetector): Boolean {
                isScaling = true
                return true
            }

            override fun onScale(detector: ScaleGestureDetector): Boolean {
                zoomAt(detector.scaleFactor, detector.focusX, detector.focusY)
                return true
            }

            override fun onScaleEnd(detector: ScaleGestureDetector) {
                isScaling = false
            }
        }
    )

    private val gestureDetector = GestureDetector(
        context,
        object : GestureDetector.SimpleOnGestureListener() {
            override fun onDown(e: MotionEvent): Boolean = true

            override fun onScroll(
                e1: MotionEvent?,
                e2: MotionEvent,
                distanceX: Float,
                distanceY: Float
            ): Boolean {
                if (!isScaling && zoom > 1.01f) {
                    panX -= distanceX
                    panY -= distanceY
                    clampPan()
                    invalidate()
                }
                return true
            }

            override fun onDoubleTap(e: MotionEvent): Boolean {
                if (zoom > 1.3f) {
                    resetView()
                } else {
                    zoomAt(2.6f, e.x, e.y)
                }
                return true
            }

            override fun onSingleTapConfirmed(e: MotionEvent): Boolean {
                handleTap(e.x, e.y)
                return true
            }
        }
    )

    fun setMapBitmap(bmp: Bitmap?) {
        mapBitmap = bmp
        resetView()
        invalidate()
    }

    fun mapAspect(): Double {
        val bmp = mapBitmap ?: return 0.55
        return bmp.height.toDouble() / bmp.width.toDouble()
    }

    fun updateState(newState: QuizStateData, items: List<GeoItemData>? = null) {
        state = newState
        if (items != null) {
            studyItems = items
            selectedStudyItem = null
        }
        invalidate()
    }

    fun setStudyOptions(query: String, heatmap: Boolean) {
        studyQueryFolded = NativeBridge.foldCzech(query.trim())
        studyHeatmap = heatmap
        if (studyQueryFolded.isNotEmpty()) {
            val matches = studyItems.filter { NativeBridge.foldCzech(it.name).contains(studyQueryFolded) }
            if (matches.size == 1) {
                selectedStudyItem = matches[0]
                centerOnItem(matches[0], 2.5f)
                onStudyItemSelected?.invoke(matches[0])
            }
        }
        invalidate()
    }

    fun resetView() {
        zoom = 1.0f
        panX = 0.0f
        panY = 0.0f
        invalidate()
    }

    private fun computeMapRect(out: RectF): Boolean {
        val bmp = mapBitmap ?: return false
        if (width <= 0 || height <= 0 || bmp.width <= 0 || bmp.height <= 0) return false
        val pad = 6f * density
        val availW = max(10f, width - 2f * pad)
        val availH = max(10f, height - 2f * pad)
        val baseScale = min(availW / bmp.width, availH / bmp.height)
        val w = bmp.width * baseScale * zoom
        val h = bmp.height * baseScale * zoom
        val x = (width - w) * 0.5f + panX
        val y = (height - h) * 0.5f + panY
        out.set(x, y, x + w, y + h)
        return true
    }

    private fun clampPan() {
        val r = RectF()
        if (!computeMapRect(r)) return
        if (zoom <= 1.01f) {
            panX = 0f
            panY = 0f
        } else {
            val maxPx = max(0f, (r.width() - width) * 0.5f + 60f * density)
            val maxPy = max(0f, (r.height() - height) * 0.5f + 60f * density)
            panX = panX.coerceIn(-maxPx, maxPx)
            panY = panY.coerceIn(-maxPy, maxPy)
        }
    }

    private fun zoomAt(factor: Float, anchorX: Float, anchorY: Float) {
        val before = RectF()
        if (!computeMapRect(before)) return
        val u = (anchorX - before.left) / before.width()
        val v = (anchorY - before.top) / before.height()

        zoom = (zoom * factor).coerceIn(1.0f, 10.0f)
        val after = RectF()
        computeMapRect(after)
        val newAx = after.left + u * after.width()
        val newAy = after.top + v * after.height()
        panX += (anchorX - newAx)
        panY += (anchorY - newAy)
        clampPan()
        invalidate()
    }

    private fun centerOnItem(item: GeoItemData, targetZoom: Float) {
        if (width <= 0 || height <= 0) return
        zoom = targetZoom.coerceIn(1.0f, 6.0f)
        panX = 0f
        panY = 0f
        val r = RectF()
        if (!computeMapRect(r)) return
        val pt = item.anchor()
        val px = r.left + pt.u * r.width()
        val py = r.top + pt.v * r.height()
        panX = width * 0.5f - px
        panY = height * 0.5f - py
        clampPan()
    }

    private fun handleTap(wx: Float, wy: Float) {
        val st = state ?: return
        val r = RectF()
        if (!computeMapRect(r)) return
        val u = ((wx - r.left) / r.width()).toDouble()
        val v = ((wy - r.top) / r.height()).toDouble()
        val aspect = mapAspect()

        if (st.mode == 2) { // Study mode: select nearest visible item
            var best: GeoItemData? = null
            var bestDistPx = 28f * density
            for (it in studyItems) {
                if (studyQueryFolded.isNotEmpty() && !NativeBridge.foldCzech(it.name).contains(studyQueryFolded)) {
                    continue
                }
                val dPx = screenDistToItem(it, wx, wy, r)
                if (dPx < bestDistPx) {
                    bestDistPx = dPx
                    best = it
                }
            }
            selectedStudyItem = best
            onStudyItemSelected?.invoke(best)
            invalidate()
        } else {
            if (st.awaitingNext || (u in 0.0..1.0 && v in 0.0..1.0)) {
                onMapTap?.invoke(u.coerceIn(0.0, 1.0), v.coerceIn(0.0, 1.0), aspect)
            }
        }
    }

    private fun screenDistToItem(it: GeoItemData, wx: Float, wy: Float, r: RectF): Float {
        if (it.pts.isEmpty()) return Float.MAX_VALUE
        var best = Float.MAX_VALUE
        if (it.poly && it.pts.size >= 2) {
            for (i in 0 until it.pts.size - 1) {
                val ax = r.left + it.pts[i].u * r.width()
                val ay = r.top + it.pts[i].v * r.height()
                val bx = r.left + it.pts[i + 1].u * r.width()
                val by = r.top + it.pts[i + 1].v * r.height()
                val abx = bx - ax
                val aby = by - ay
                val ab2 = abx * abx + aby * aby
                val t = if (ab2 > 1e-6f) (((wx - ax) * abx + (wy - ay) * aby) / ab2).coerceIn(0f, 1f) else 0f
                val d = hypot(wx - (ax + t * abx), wy - (ay + t * aby))
                if (d < best) best = d
            }
        } else {
            for (pt in it.pts) {
                val px = r.left + pt.u * r.width()
                val py = r.top + pt.v * r.height()
                val d = hypot(wx - px, wy - py)
                if (d < best) best = d
            }
        }
        return best
    }

    override fun onTouchEvent(event: MotionEvent): Boolean {
        scaleDetector.onTouchEvent(event)
        gestureDetector.onTouchEvent(event)
        return true
    }

    override fun onDraw(canvas: Canvas) {
        super.onDraw(canvas)
        canvas.drawRect(0f, 0f, width.toFloat(), height.toFloat(), bgPaint)

        val bmp = mapBitmap ?: return
        if (!computeMapRect(destRect)) return

        canvas.drawBitmap(bmp, null, destRect, bmpPaint)
        canvas.drawRect(destRect, borderPaint)

        val st = state ?: return
        val tolMult = st.tolMult.toFloat()

        when (st.mode) {
            2 -> drawStudyOverlay(canvas, destRect, tolMult)
            1 -> drawReverseQuizOverlay(canvas, destRect, st, tolMult)
            else -> drawQuizOverlay(canvas, destRect, st, tolMult)
        }
    }

    private fun drawStudyOverlay(canvas: Canvas, mr: RectF, tolMult: Float) {
        val visible = ArrayList<GeoItemData>()
        for (it in studyItems) {
            if (studyQueryFolded.isNotEmpty() && !NativeBridge.foldCzech(it.name).contains(studyQueryFolded)) {
                continue
            }
            visible.add(it)
            val col = if (studyHeatmap) NativeBridge.masteryColor(it.bucket) else NativeBridge.categoryColor(it.cat)
            val sel = (it == selectedStudyItem)
            drawItemGeometry(canvas, it, mr, col, tolMult, sel, sel)
        }
        if (studyQueryFolded.isNotEmpty() && visible.size in 1..6) {
            for (it in visible) {
                val col = if (studyHeatmap) NativeBridge.masteryColor(it.bucket) else NativeBridge.categoryColor(it.cat)
                val pt = it.anchor()
                drawLabelPill(canvas, mr.left + pt.u * mr.width(), mr.top + pt.v * mr.height(), it.name, col)
            }
        }
        selectedStudyItem?.let { sel ->
            val col = if (studyHeatmap) NativeBridge.masteryColor(sel.bucket) else NativeBridge.categoryColor(sel.cat)
            val pt = sel.anchor()
            drawItemGeometry(canvas, sel, mr, col, tolMult, true, true)
            val lbl = if (sel.pTotal > 0) "${sel.name} (${sel.pCorrect}/${sel.pTotal})" else sel.name
            drawLabelPill(canvas, mr.left + pt.u * mr.width(), mr.top + pt.v * mr.height(), lbl, col)
        }
    }

    private fun drawReverseQuizOverlay(canvas: Canvas, mr: RectF, st: QuizStateData, tolMult: Float) {
        val item = st.current ?: return
        val col = if (!st.awaitingNext) {
            Color.rgb(37, 99, 235)
        } else if (st.lastGrade == 1) {
            Color.rgb(16, 163, 74)
        } else {
            Color.rgb(220, 38, 38)
        }
        drawItemGeometry(canvas, item, mr, col, tolMult, true, true)
        if (st.awaitingNext) {
            val pt = item.anchor()
            drawLabelPill(canvas, mr.left + pt.u * mr.width(), mr.top + pt.v * mr.height(), item.name, col)
        }
    }

    private fun drawQuizOverlay(canvas: Canvas, mr: RectF, st: QuizStateData, tolMult: Float) {
        // Active hint circle
        if (!st.awaitingNext && st.hintActive) {
            val hx = mr.left + st.hintCenter.u * mr.width()
            val hy = mr.top + st.hintCenter.v * mr.height()
            val hr = (st.hintRadius * mr.width()).toFloat()
            fillPaint.color = Color.argb(38, 245, 158, 11)
            canvas.drawCircle(hx, hy, hr, fillPaint)
            dashPaint.color = Color.argb(220, 217, 119, 6)
            dashPaint.strokeWidth = 2.5f * density
            canvas.drawCircle(hx, hy, hr, dashPaint)
        }

        if (st.awaitingNext && st.current != null) {
            val item = st.current
            val targetCol = if (st.lastGrade == 4) Color.rgb(37, 99, 235) else Color.rgb(16, 163, 74)
            drawItemGeometry(canvas, item, mr, targetCol, tolMult, true, true)

            if (st.hasLastClick) {
                val cx = mr.left + st.lastClick.u * mr.width()
                val cy = mr.top + st.lastClick.v * mr.height()
                val tx = mr.left + st.lastNearest.u * mr.width()
                val ty = mr.top + st.lastNearest.v * mr.height()

                val clickCol = when (st.lastGrade) {
                    1 -> Color.rgb(16, 163, 74)
                    2 -> Color.rgb(217, 119, 6)
                    else -> Color.rgb(220, 38, 38)
                }
                if (st.lastGrade != 1) {
                    dashPaint.color = clickCol
                    dashPaint.strokeWidth = 2.5f * density
                    canvas.drawLine(cx, cy, tx, ty, dashPaint)
                }
                drawPin(canvas, cx, cy, clickCol, 6f * density)
            }

            val lx = mr.left + st.lastNearest.u * mr.width()
            val ly = mr.top + st.lastNearest.v * mr.height()
            drawLabelPill(canvas, lx, ly, item.name, targetCol)
        }
    }

    private fun drawItemGeometry(
        canvas: Canvas,
        item: GeoItemData,
        mr: RectF,
        col: Int,
        tolMult: Float,
        showTol: Boolean,
        emphasize: Boolean
    ) {
        val tolPx = item.radius * tolMult * mr.width()
        val r = Color.red(col)
        val g = Color.green(col)
        val b = Color.blue(col)

        if (item.poly && item.pts.size >= 2) {
            tmpPath.reset()
            for (i in item.pts.indices) {
                val px = mr.left + item.pts[i].u * mr.width()
                val py = mr.top + item.pts[i].v * mr.height()
                if (i == 0) tmpPath.moveTo(px, py) else tmpPath.lineTo(px, py)
            }
            if (showTol) {
                strokePaint.color = Color.argb(52, r, g, b)
                strokePaint.strokeWidth = max(12f * density, tolPx * 2f)
                canvas.drawPath(tmpPath, strokePaint)
            }
            strokePaint.color = Color.argb(230, 255, 255, 255)
            strokePaint.strokeWidth = (if (emphasize) 7.5f else 4.5f) * density
            canvas.drawPath(tmpPath, strokePaint)

            strokePaint.color = col
            strokePaint.strokeWidth = (if (emphasize) 4.2f else 2.5f) * density
            canvas.drawPath(tmpPath, strokePaint)
        } else {
            for (pt in item.pts) {
                val px = mr.left + pt.u * mr.width()
                val py = mr.top + pt.v * mr.height()
                if (showTol) {
                    fillPaint.color = Color.argb(42, r, g, b)
                    canvas.drawCircle(px, py, tolPx, fillPaint)
                    strokePaint.color = Color.argb(185, r, g, b)
                    strokePaint.strokeWidth = 2f * density
                    canvas.drawCircle(px, py, tolPx, strokePaint)
                }
                drawPin(canvas, px, py, col, (if (emphasize) 6.5f else 4.2f) * density)
            }
        }
    }

    private fun drawPin(canvas: Canvas, x: Float, y: Float, col: Int, radius: Float) {
        fillPaint.color = Color.argb(245, 255, 255, 255)
        canvas.drawCircle(x, y, radius + 2.2f * density, fillPaint)
        fillPaint.color = col
        canvas.drawCircle(x, y, radius, fillPaint)
    }

    private fun drawLabelPill(canvas: Canvas, cx: Float, cy: Float, text: String, bgCol: Int) {
        val tw = textPaint.measureText(text)
        val fm = textPaint.fontMetrics
        val th = fm.descent - fm.ascent
        val padX = 10f * density
        val padY = 5f * density
        val bw = tw + 2f * padX
        val bh = th + 2f * padY

        var bx = cx - bw * 0.5f
        var by = cy - bh - 14f * density
        if (by < 8f * density) by = cy + 14f * density
        bx = bx.coerceIn(8f * density, max(8f * density, width - bw - 8f * density))
        by = by.coerceIn(8f * density, max(8f * density, height - bh - 8f * density))

        val rr = 8f * density
        val shadowRect = RectF(bx + 2f * density, by + 2f * density, bx + bw + 2f * density, by + bh + 2f * density)
        canvas.drawRoundRect(shadowRect, rr, rr, pillShadowPaint)

        val pillRect = RectF(bx, by, bx + bw, by + bh)
        fillPaint.color = bgCol
        canvas.drawRoundRect(pillRect, rr, rr, fillPaint)

        strokePaint.color = Color.argb(230, 255, 255, 255)
        strokePaint.strokeWidth = 1.5f * density
        canvas.drawRoundRect(pillRect, rr, rr, strokePaint)

        canvas.drawText(text, bx + padX, by + padY - fm.ascent, textPaint)
    }
}
