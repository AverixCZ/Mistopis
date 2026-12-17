package cz.mistopis.app

import android.app.AlertDialog
import android.graphics.Bitmap
import android.graphics.BitmapFactory
import android.graphics.Color
import android.graphics.drawable.GradientDrawable
import android.os.Bundle
import android.text.Editable
import android.text.TextWatcher
import android.view.View
import android.widget.*
import androidx.appcompat.app.AppCompatActivity
import java.io.File

class MainActivity : AppCompatActivity() {

    private lateinit var mapView: MapView
    private lateinit var bannerBox: LinearLayout
    private lateinit var titleTxt: TextView
    private lateinit var catBadge: TextView
    private lateinit var statsTxt: TextView
    private lateinit var feedbackTxt: TextView
    private lateinit var studyBar: LinearLayout
    private lateinit var searchEdit: EditText
    private lateinit var heatmapSwitch: CheckBox
    private lateinit var choicesGrid: LinearLayout
    private lateinit var choiceBtns: Array<Button>
    private lateinit var regionBtns: Array<Button>
    private lateinit var hintBtn: Button
    private lateinit var skipBtn: Button
    private lateinit var nextBtn: Button
    private lateinit var filterBtn: Button
    private lateinit var resetZoomBtn: Button

    private var currentState: QuizStateData? = null
    private var loadedRegion: Int = -1
    private val bitmapCache = HashMap<Int, Bitmap>()

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        setContentView(R.layout.activity_main)

        mapView = findViewById(R.id.mapView)
        bannerBox = findViewById(R.id.bannerBox)
        titleTxt = findViewById(R.id.titleTxt)
        catBadge = findViewById(R.id.catBadge)
        statsTxt = findViewById(R.id.statsTxt)
        feedbackTxt = findViewById(R.id.feedbackTxt)
        studyBar = findViewById(R.id.studyBar)
        searchEdit = findViewById(R.id.searchEdit)
        heatmapSwitch = findViewById(R.id.heatmapSwitch)
        choicesGrid = findViewById(R.id.choicesGrid)
        choiceBtns = arrayOf(
            findViewById(R.id.choiceBtn0),
            findViewById(R.id.choiceBtn1),
            findViewById(R.id.choiceBtn2),
            findViewById(R.id.choiceBtn3)
        )
        regionBtns = arrayOf(
            findViewById(R.id.btnCr),
            findViewById(R.id.btnEvropa),
            findViewById(R.id.btnSvet)
        )
        hintBtn = findViewById(R.id.btnHint)
        skipBtn = findViewById(R.id.btnSkip)
        nextBtn = findViewById(R.id.btnNext)
        filterBtn = findViewById(R.id.btnFilters)
        resetZoomBtn = findViewById(R.id.btnResetZoom)

        val progressFile = File(filesDir, "progress.tsv").absolutePath
        applyStateJson(NativeBridge.init(progressFile), reloadStudy = true)

        mapView.onMapTap = { u, v, aspect ->
            val st = currentState
            if (st != null && st.mode != 2) {
                if (st.awaitingNext) {
                    applyStateJson(NativeBridge.nextQuestion())
                } else if (st.mode == 0 && !st.finished) {
                    applyStateJson(NativeBridge.submitClick(u, v, aspect))
                }
            }
        }

        mapView.onStudyItemSelected = { item ->
            if (item != null) {
                val extra = if (item.pTotal > 0) " • Úspěšnost ${item.pCorrect}/${item.pTotal}" else ""
                feedbackTxt.text = "Vybráno: ${item.name} (${item.catName})$extra"
            } else {
                feedbackTxt.text = "Klepni na bod nebo řeku na mapě pro zobrazení názvu."
            }
        }

        for (i in 0..2) {
            regionBtns[i].setOnClickListener {
                if (currentState?.region != i) {
                    applyStateJson(NativeBridge.selectRegion(i), reloadStudy = true)
                }
            }
        }

        for (i in 0..3) {
            choiceBtns[i].setOnClickListener {
                val st = currentState ?: return@setOnClickListener
                if (st.mode == 1 && !st.awaitingNext && !st.finished) {
                    applyStateJson(NativeBridge.submitChoice(i))
                }
            }
        }

        hintBtn.setOnClickListener {
            val st = currentState ?: return@setOnClickListener
            if (st.mode == 0 && !st.awaitingNext && !st.finished) {
                applyStateJson(NativeBridge.requestHint(mapView.mapAspect()))
            }
        }

        skipBtn.setOnClickListener {
            val st = currentState ?: return@setOnClickListener
            if (st.mode != 2 && !st.awaitingNext && !st.finished) {
                applyStateJson(NativeBridge.skipCurrent())
            }
        }

        nextBtn.setOnClickListener {
            applyStateJson(NativeBridge.nextQuestion())
        }

        resetZoomBtn.setOnClickListener {
            mapView.resetView()
        }

        filterBtn.setOnClickListener {
            showSettingsDialog()
        }

        searchEdit.addTextChangedListener(object : TextWatcher {
            override fun beforeTextChanged(s: CharSequence?, start: Int, count: Int, after: Int) {}
            override fun onTextChanged(s: CharSequence?, start: Int, before: Int, count: Int) {
                mapView.setStudyOptions(s?.toString() ?: "", heatmapSwitch.isChecked)
            }
            override fun afterTextChanged(s: Editable?) {}
        })

        heatmapSwitch.setOnCheckedChangeListener { _, checked ->
            mapView.setStudyOptions(searchEdit.text?.toString() ?: "", checked)
        }
    }

    private fun loadBitmapForRegion(region: Int, mapFile: String): Bitmap? {
        bitmapCache[region]?.let { return it }
        return try {
            assets.open("maps/$mapFile").use { stream ->
                val opts = BitmapFactory.Options().apply { inPreferredConfig = Bitmap.Config.RGB_565 }
                BitmapFactory.decodeStream(stream, null, opts)?.also { bitmapCache[region] = it }
            }
        } catch (_: Exception) {
            null
        }
    }

    private fun applyStateJson(json: String, reloadStudy: Boolean = false) {
        val st = NativeBridge.parseState(json)
        currentState = st

        if (loadedRegion != st.region) {
            loadedRegion = st.region
            mapView.setMapBitmap(loadBitmapForRegion(st.region, st.mapFile))
        }

        val studyItems = if (reloadStudy || st.mode == 2) {
            NativeBridge.parseStudyItems(NativeBridge.getStudyItemsJson())
        } else {
            null
        }
        mapView.updateState(st, studyItems)
        renderUi(st)
    }

    private fun stylePill(v: View, bgColor: Int, strokeColor: Int = Color.TRANSPARENT) {
        val d = GradientDrawable().apply {
            cornerRadius = 18f * resources.displayMetrics.density
            setColor(bgColor)
            if (strokeColor != Color.TRANSPARENT) {
                setStroke((2f * resources.displayMetrics.density).toInt(), strokeColor)
            }
        }
        v.backgroundTintList = null
        v.background = d
    }

    private fun renderUi(st: QuizStateData) {
        // Region buttons highlight
        for (i in 0..2) {
            val active = (st.region == i)
            stylePill(
                regionBtns[i],
                if (active) Color.rgb(37, 99, 235) else Color.rgb(51, 65, 85)
            )
            regionBtns[i].setTextColor(Color.WHITE)
        }

        // Stats chip
        val pct = if (st.answered > 0) " • ${st.accuracy.toInt()} %" else ""
        val strk = if (st.streak > 0) " • 🔥${st.streak}" else ""
        statsTxt.text = "${st.answered}/${st.queueSize}$pct$strk"

        // Banner background based on grade
        val bannerBg = if (st.mode != 2 && st.awaitingNext) {
            when (st.lastGrade) {
                1 -> Color.rgb(236, 253, 245)
                2, 4 -> Color.rgb(255, 251, 235)
                else -> Color.rgb(254, 242, 242)
            }
        } else {
            Color.WHITE
        }
        bannerBox.setBackgroundColor(bannerBg)

        studyBar.visibility = if (st.mode == 2) View.VISIBLE else View.GONE
        choicesGrid.visibility = if (st.mode == 1 && !st.finished && st.queueSize > 0) View.VISIBLE else View.GONE

        if (st.mode == 2) {
            titleTxt.text = "Učení — ${st.regionName}"
            catBadge.visibility = View.VISIBLE
            catBadge.text = "${st.poolSize} pojmů"
            stylePill(catBadge, Color.rgb(51, 65, 85))
            feedbackTxt.text = "Klepni na bod nebo řeku na mapě. Zvládnuto: ${st.masteredCount}/${st.poolSize}"
            hintBtn.visibility = View.GONE
            skipBtn.visibility = View.GONE
            nextBtn.visibility = View.GONE
        } else if (st.queueSize == 0) {
            titleTxt.text = "Vyber kategorii ve Filtrech"
            catBadge.visibility = View.GONE
            feedbackTxt.text = "Žádné pojmy neodpovídají filtru."
            hintBtn.visibility = View.GONE
            skipBtn.visibility = View.GONE
            nextBtn.visibility = View.GONE
        } else if (st.finished) {
            titleTxt.text = "Hotovo! ${st.accuracy.toInt()} % (${st.correct}/${st.answered})"
            catBadge.visibility = View.GONE
            feedbackTxt.text = if (st.mistakesCount > 0) {
                "Chyb: ${st.mistakesCount} — otevři Filtry a zvol Procvičit chyby nebo Nový test."
            } else {
                "Perfektní výsledek bez jediné chyby!"
            }
            hintBtn.visibility = View.GONE
            skipBtn.visibility = View.GONE
            nextBtn.visibility = View.GONE
        } else {
            val cur = st.current
            if (cur != null) {
                catBadge.visibility = View.VISIBLE
                catBadge.text = cur.catName
                stylePill(catBadge, NativeBridge.categoryColor(cur.cat))
            }
            if (st.mode == 1) {
                // Reverse Quiz (4 choices)
                titleTxt.text = if (st.awaitingNext && cur != null) cur.name else "Co je zvýrazněno na mapě?"
                feedbackTxt.text = if (!st.awaitingNext) {
                    "Vyber správný název z možností dole:"
                } else when (st.lastGrade) {
                    1 -> "✓ Správně! Klepni na Další nebo na mapu."
                    4 -> "→ Přeskočeno — správná odpověď je zeleně."
                    else -> "✗ Špatně — přidáno k zopakování."
                }
                for (i in 0..3) {
                    if (i < st.choices.size) {
                        choiceBtns[i].visibility = View.VISIBLE
                        choiceBtns[i].text = "${i + 1}) ${st.choices[i]}"
                        choiceBtns[i].isEnabled = !st.awaitingNext
                        val bg = if (!st.awaitingNext) {
                            Color.WHITE
                        } else if (i == st.correctChoiceIdx) {
                            Color.rgb(220, 252, 231)
                        } else if (i == st.selectedChoiceIdx) {
                            Color.rgb(254, 226, 226)
                        } else {
                            Color.rgb(241, 245, 249)
                        }
                        val stroke = if (st.awaitingNext && i == st.correctChoiceIdx) {
                            Color.rgb(22, 163, 74)
                        } else if (st.awaitingNext && i == st.selectedChoiceIdx) {
                            Color.rgb(220, 38, 38)
                        } else {
                            Color.rgb(203, 213, 225)
                        }
                        stylePill(choiceBtns[i], bg, stroke)
                        choiceBtns[i].setTextColor(Color.rgb(15, 23, 42))
                    } else {
                        choiceBtns[i].visibility = View.GONE
                    }
                }
                hintBtn.visibility = View.GONE
                skipBtn.visibility = if (st.awaitingNext) View.GONE else View.VISIBLE
                nextBtn.visibility = if (st.awaitingNext) View.VISIBLE else View.GONE
            } else {
                // Standard map click quiz
                titleTxt.text = cur?.name ?: ""
                feedbackTxt.text = if (!st.awaitingNext) {
                    if (st.hintActive) "Nápověda: cíl leží v oranžovém kruhu"
                    else if (cur?.poly == true) "Klepni kamkoliv na linii řeky/pohoří"
                    else "Klepni na slepou mapu, kde se nachází"
                } else when (st.lastGrade) {
                    1 -> "✓ Správně! (~${st.lastDistKm} km) — klepni na mapu pro další"
                    2 -> "◐ Těsně vedle! (~${st.lastDistKm} km)"
                    4 -> "→ Přeskočeno — cíl je zvýrazněn"
                    else -> "✗ Vedle! (~${st.lastDistKm} km)"
                }
                hintBtn.visibility = if (st.awaitingNext) View.GONE else View.VISIBLE
                hintBtn.isEnabled = !st.hintActive
                skipBtn.visibility = if (st.awaitingNext) View.GONE else View.VISIBLE
                nextBtn.visibility = if (st.awaitingNext) View.VISIBLE else View.GONE
            }
        }
    }

    private fun showSettingsDialog() {
        val st = currentState ?: return
        val scroll = ScrollView(this)
        val pad = (16 * resources.displayMetrics.density).toInt()
        val box = LinearLayout(this).apply {
            orientation = LinearLayout.VERTICAL
            setPadding(pad, pad, pad, pad)
        }
        scroll.addView(box)

        fun addHeader(text: String) {
            box.addView(TextView(this).apply {
                this.text = text
                textSize = 13f
                setTextColor(Color.rgb(71, 85, 105))
                setPadding(0, (10 * resources.displayMetrics.density).toInt(), 0, (4 * resources.displayMetrics.density).toInt())
            })
        }

        // 1. Mode selector
        addHeader("REŽIM PROCVIČOVÁNÍ")
        val modeSpinner = Spinner(this).apply {
            adapter = ArrayAdapter(
                this@MainActivity,
                android.R.layout.simple_spinner_dropdown_item,
                arrayOf("Kvíz (klikání na mapu)", "Poznej na mapě (4 možnosti)", "Učení (prohlížení mapy)")
            )
            setSelection(st.mode)
        }
        box.addView(modeSpinner)

        // 2. Category filters
        addHeader("FILTRY KATEGORIÍ (${st.regionName})")
        val catChecks = ArrayList<CheckBox>()
        val quickRow = LinearLayout(this).apply { orientation = LinearLayout.HORIZONTAL }
        val btnAll = Button(this).apply { text = "Vybrat vše" }
        val btnNone = Button(this).apply { text = "Zrušit vše" }
        quickRow.addView(btnAll, LinearLayout.LayoutParams(0, LinearLayout.LayoutParams.WRAP_CONTENT, 1f))
        quickRow.addView(btnNone, LinearLayout.LayoutParams(0, LinearLayout.LayoutParams.WRAP_CONTENT, 1f))
        box.addView(quickRow)

        for (i in 0 until NativeBridge.CATEGORY_NAMES.size) {
            val cb = CheckBox(this).apply {
                text = "${NativeBridge.CATEGORY_NAMES[i]} (${st.catCounts[i]})"
                isChecked = st.filters[i]
                visibility = if (st.catCounts[i] == 0) View.GONE else View.VISIBLE
            }
            catChecks.add(cb)
            box.addView(cb)
        }
        btnAll.setOnClickListener { catChecks.forEach { it.isChecked = true } }
        btnNone.setOnClickListener { catChecks.forEach { it.isChecked = false } }

        // 3. Round length & Tolerance
        addHeader("DÉLKA KOLA A TOLERANCE")
        val roundLimits = intArrayOf(0, 10, 20, 50)
        val roundSpinner = Spinner(this).apply {
            adapter = ArrayAdapter(
                this@MainActivity,
                android.R.layout.simple_spinner_dropdown_item,
                arrayOf("Všechny pojmy", "Mikro-sada: 10 pojmů", "Mikro-sada: 20 pojmů", "Mikro-sada: 50 pojmů")
            )
            setSelection(roundLimits.indexOf(st.roundLimit).coerceAtLeast(0))
        }
        box.addView(roundSpinner)

        val diffSpinner = Spinner(this).apply {
            adapter = ArrayAdapter(
                this@MainActivity,
                android.R.layout.simple_spinner_dropdown_item,
                arrayOf("Tolerance: Přísná", "Tolerance: Normální", "Tolerance: Volná")
            )
            setSelection(st.difficulty)
        }
        box.addView(diffSpinner)

        val repeatCb = CheckBox(this).apply {
            text = "Opakovat chyby v kole (Leitner)"
            isChecked = st.repeatMistakes
        }
        box.addView(repeatCb)

        val smartCb = CheckBox(this).apply {
            text = "Chytré pořadí (slabé a nové dřív)"
            isChecked = st.smartOrder
        }
        box.addView(smartCb)

        addHeader("POKROK: Zvládnuto ${st.masteredCount} / ${st.poolSize}  •  Chyb v kole: ${st.mistakesCount}")

        val builder = AlertDialog.Builder(this)
            .setTitle("Filtry a nastavení")
            .setView(scroll)
            .setPositiveButton("Použít") { _, _ ->
                val newFilters = BooleanArray(catChecks.size) { catChecks[it].isChecked }
                val filtersChanged = !newFilters.contentEquals(st.filters)
                if (filtersChanged) {
                    NativeBridge.setFilters(newFilters)
                }
                NativeBridge.setSettings(
                    diffSpinner.selectedItemPosition,
                    roundLimits[roundSpinner.selectedItemPosition],
                    repeatCb.isChecked,
                    smartCb.isChecked
                )
                val finalJson = NativeBridge.selectMode(modeSpinner.selectedItemPosition)
                applyStateJson(finalJson, reloadStudy = true)
            }
            .setNeutralButton("Nový test") { _, _ ->
                applyStateJson(NativeBridge.restartQuiz(false), reloadStudy = true)
            }

        if (st.mistakesCount > 0) {
            builder.setNegativeButton("Procvičit chyby (${st.mistakesCount})") { _, _ ->
                applyStateJson(NativeBridge.restartQuiz(true), reloadStudy = true)
            }
        } else {
            builder.setNegativeButton("Zavřít", null)
        }
        builder.show()
    }
}
