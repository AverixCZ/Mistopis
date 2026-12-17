package cz.mistopis.app

import android.graphics.Color
import org.json.JSONArray
import org.json.JSONObject
import java.text.Normalizer

data class GeoPointData(val u: Float, val v: Float)

data class GeoItemData(
    val name: String,
    val cat: Int,
    val catName: String,
    val radius: Float,
    val poly: Boolean,
    val bucket: Int,
    val pCorrect: Int,
    val pTotal: Int,
    val pts: List<GeoPointData>
) {
    fun anchor(): GeoPointData = if (pts.isEmpty()) GeoPointData(0.5f, 0.5f) else pts[pts.size / 2]
}

data class QuizStateData(
    val region: Int,
    val regionName: String,
    val mapFile: String,
    val widthKm: Double,
    val mode: Int,
    val difficulty: Int,
    val tolMult: Double,
    val roundLimit: Int,
    val repeatMistakes: Boolean,
    val smartOrder: Boolean,
    val catCounts: IntArray,
    val filters: BooleanArray,
    val poolSize: Int,
    val queueSize: Int,
    val answered: Int,
    val correct: Int,
    val streak: Int,
    val bestStreak: Int,
    val mistakesCount: Int,
    val masteredCount: Int,
    val accuracy: Double,
    val awaitingNext: Boolean,
    val finished: Boolean,
    val drillingMistakes: Boolean,
    val lastGrade: Int,
    val hasLastClick: Boolean,
    val lastClick: GeoPointData,
    val lastNearest: GeoPointData,
    val lastDistKm: Int,
    val hintActive: Boolean,
    val hintCenter: GeoPointData,
    val hintRadius: Double,
    val current: GeoItemData?,
    val correctChoiceIdx: Int,
    val selectedChoiceIdx: Int,
    val choices: List<String>
)

object NativeBridge {
    init {
        System.loadLibrary("mistopis_jni")
    }

    @JvmStatic external fun init(progressPath: String): String
    @JvmStatic external fun getStateJson(): String
    @JvmStatic external fun getStudyItemsJson(): String
    @JvmStatic external fun selectRegion(regionIdx: Int): String
    @JvmStatic external fun selectMode(modeIdx: Int): String
    @JvmStatic external fun setFilters(filters: BooleanArray): String
    @JvmStatic external fun setSettings(
        difficultyIdx: Int,
        roundLimit: Int,
        repeatMistakes: Boolean,
        smartOrder: Boolean
    ): String
    @JvmStatic external fun submitClick(u: Double, v: Double, aspect: Double): String
    @JvmStatic external fun submitChoice(idx: Int): String
    @JvmStatic external fun requestHint(aspect: Double): String
    @JvmStatic external fun skipCurrent(): String
    @JvmStatic external fun nextQuestion(): String
    @JvmStatic external fun restartQuiz(onlyMistakes: Boolean): String

    val CATEGORY_NAMES = arrayOf(
        "Státy a regiony",
        "Města",
        "Orografie",
        "Řeky",
        "Ostatní hydrosféra",
        "Ostatní pojmy"
    )

    fun categoryColor(cat: Int): Int = when (cat) {
        0 -> Color.rgb(143, 56, 184)
        1 -> Color.rgb(220, 48, 48)
        2 -> Color.rgb(171, 92, 31)
        3 -> Color.rgb(26, 112, 217)
        4 -> Color.rgb(10, 158, 179)
        5 -> Color.rgb(36, 148, 69)
        else -> Color.rgb(80, 80, 80)
    }

    fun masteryColor(bucket: Int): Int = when (bucket) {
        3 -> Color.rgb(22, 163, 74)   // Mastered - green
        2 -> Color.rgb(224, 143, 15)  // Learning - amber
        1 -> Color.rgb(217, 46, 46)   // Weak - red
        else -> Color.rgb(107, 122, 143) // Unseen - slate gray
    }

    fun foldCzech(s: String): String {
        val norm = Normalizer.normalize(s, Normalizer.Form.NFD)
        return norm.replace(Regex("\\p{InCombiningDiacriticalMarks}+"), "").lowercase()
    }

    private fun parseItem(o: JSONObject): GeoItemData {
        val ptsArr = o.getJSONArray("pts")
        val pts = ArrayList<GeoPointData>(ptsArr.length())
        for (i in 0 until ptsArr.length()) {
            val pair = ptsArr.getJSONArray(i)
            pts.add(GeoPointData(pair.getDouble(0).toFloat(), pair.getDouble(1).toFloat()))
        }
        return GeoItemData(
            name = o.getString("name"),
            cat = o.getInt("cat"),
            catName = o.getString("catName"),
            radius = o.getDouble("radius").toFloat(),
            poly = o.getBoolean("poly"),
            bucket = o.getInt("bucket"),
            pCorrect = o.getInt("pCorrect"),
            pTotal = o.getInt("pTotal"),
            pts = pts
        )
    }

    fun parseState(json: String): QuizStateData {
        val o = JSONObject(json)
        val ccArr = o.getJSONArray("catCounts")
        val catCounts = IntArray(ccArr.length()) { ccArr.getInt(it) }
        val flArr = o.getJSONArray("filters")
        val filters = BooleanArray(flArr.length()) { flArr.getBoolean(it) }

        val lc = o.getJSONArray("lastClick")
        val ln = o.getJSONArray("lastNearest")
        val hc = o.getJSONArray("hintCenter")
        val cur = if (o.isNull("current")) null else parseItem(o.getJSONObject("current"))

        val chArr = o.getJSONArray("choices")
        val choices = List(chArr.length()) { chArr.getString(it) }

        return QuizStateData(
            region = o.getInt("region"),
            regionName = o.getString("regionName"),
            mapFile = o.getString("mapFile"),
            widthKm = o.getDouble("widthKm"),
            mode = o.getInt("mode"),
            difficulty = o.getInt("difficulty"),
            tolMult = o.getDouble("tolMult"),
            roundLimit = o.getInt("roundLimit"),
            repeatMistakes = o.getBoolean("repeatMistakes"),
            smartOrder = o.getBoolean("smartOrder"),
            catCounts = catCounts,
            filters = filters,
            poolSize = o.getInt("poolSize"),
            queueSize = o.getInt("queueSize"),
            answered = o.getInt("answered"),
            correct = o.getInt("correct"),
            streak = o.getInt("streak"),
            bestStreak = o.getInt("bestStreak"),
            mistakesCount = o.getInt("mistakesCount"),
            masteredCount = o.getInt("masteredCount"),
            accuracy = o.getDouble("accuracy"),
            awaitingNext = o.getBoolean("awaitingNext"),
            finished = o.getBoolean("finished"),
            drillingMistakes = o.getBoolean("drillingMistakes"),
            lastGrade = o.getInt("lastGrade"),
            hasLastClick = o.getBoolean("hasLastClick"),
            lastClick = GeoPointData(lc.getDouble(0).toFloat(), lc.getDouble(1).toFloat()),
            lastNearest = GeoPointData(ln.getDouble(0).toFloat(), ln.getDouble(1).toFloat()),
            lastDistKm = o.getInt("lastDistKm"),
            hintActive = o.getBoolean("hintActive"),
            hintCenter = GeoPointData(hc.getDouble(0).toFloat(), hc.getDouble(1).toFloat()),
            hintRadius = o.getDouble("hintRadius"),
            current = cur,
            correctChoiceIdx = o.getInt("correctChoiceIdx"),
            selectedChoiceIdx = o.getInt("selectedChoiceIdx"),
            choices = choices
        )
    }

    fun parseStudyItems(json: String): List<GeoItemData> {
        val arr = JSONArray(json)
        return List(arr.length()) { parseItem(arr.getJSONObject(it)) }
    }
}
