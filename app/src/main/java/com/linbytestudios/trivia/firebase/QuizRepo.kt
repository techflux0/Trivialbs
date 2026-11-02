package com.linbytestudios.trivia.firebase

import android.util.Log
import com.google.firebase.firestore.FirebaseFirestore

/**
 * PHASE 6 – Quiz System
 *
 * Firebase collection structure (as specified):
 *   Categories (collection)
 *   └── {categoryId} (document)
 *       └── Questions (sub-collection)
 *           └── {questionId} (document)
 *               • text: String
 *               • options: List<String>   (exactly 4)
 *               • correctIndex: Long
 *               • explanation: String
 *               • hint: String
 *
 * Data flow:
 *   fetchAllCategories()
 *     → for each category → fetchQuestionsForCategory()
 *       → nativeAddQuestion() (per question)
 *     → nativeQuizLoadComplete()
 *
 * C++ QuizManager stores all questions indexed by category ID.
 * Scenes request questions via QuizManager::getQuestionsForCategory().
 */
class QuizRepository {

    companion object {
        private const val TAG = "QuizRepository"
        private const val CATEGORIES_COLLECTION = "Categories"
        private const val QUESTIONS_SUBCOLLECTION = "Questions"

        init { System.loadLibrary("LinByte") }

        /**
         * Push one question into C++ QuizManager.
         * @param categoryId   e.g. "science", "history"
         * @param questionId   Firestore document ID
         * @param text         question text
         * @param option0-3   answer choices (always exactly 4)
         * @param correctIndex 0-based index of correct answer
         * @param explanation  post-answer explanation text
         * @param hint         hint text shown when hint powerup is used
         */
        @JvmStatic external fun nativeAddQuestion(
            categoryId: String, questionId: String,
            text: String,
            option0: String, option1: String, option2: String, option3: String,
            correctIndex: Int,
            explanation: String, hint: String
        )

        /** All categories + questions have been pushed. */
        @JvmStatic external fun nativeQuizLoadComplete(totalCategories: Int, totalQuestions: Int)

        /** Clear all quiz data before a fresh fetch. */
        @JvmStatic external fun nativeClearQuizData()

        /** Notify C++ that a category fetch failed (C++ can show an error state). */
        @JvmStatic external fun nativeQuizLoadFailed(error: String)
    }

    private val db = FirebaseFirestore.getInstance()

    // In-memory cache: categoryId → list of questions
    private val cache = HashMap<String, List<QuizQuestion>>()
    private var isLoadingAll = false

    data class QuizQuestion(
        val id: String,
        val text: String,
        val options: List<String>,
        val correctIndex: Int,
        val explanation: String,
        val hint: String
    )

    /**
     * Fetch all categories, then fetch questions for each.
     * Uses cached questions when available to avoid redundant network calls.
     */
    /**
     * Called from C++ at the start of each match: pull a brand-new pool from
     * Firestore, ignoring (and clearing) the in-memory cache so questions are
     * always fresh.
     */
    fun requestFreshQuiz() {
        cache.clear()
        fetchAllCategories(forceFresh = true)
    }

    fun fetchAllCategories(forceFresh: Boolean = false, onComplete: (() -> Unit)? = null) {
        if (isLoadingAll) {
            Log.d(TAG, "Quiz load already in progress")
            return
        }
        isLoadingAll = true
        Log.d(TAG, "Fetching quiz categories… (fresh=$forceFresh)")
        nativeClearQuizData()

        db.collection(CATEGORIES_COLLECTION)
            .get()
            .addOnSuccessListener { catSnapshot ->
                val categories = catSnapshot.documents.map { it.id }.distinct()
                Log.d(TAG, "Found ${categories.size} categories")

                if (categories.isEmpty()) {
                    isLoadingAll = false
                    nativeQuizLoadComplete(0, 0)
                    onComplete?.invoke()
                    return@addOnSuccessListener
                }

                var completed = 0
                var totalQuestions = 0
                val seenQuestionKeys = HashSet<String>()

                fun markComplete() {
                    completed++
                    if (completed == categories.size) {
                        isLoadingAll = false
                        nativeQuizLoadComplete(categories.size, totalQuestions)
                        Log.d(TAG, "Quiz load complete: $categories.size categories, $totalQuestions questions")
                        onComplete?.invoke()
                    }
                }

                for (catId in categories) {
                    // Use cache if available (skipped entirely on a fresh fetch)
                    val cached = if (forceFresh) null else cache[catId]
                    if (cached != null) {
                        cached.forEach { q ->
                            if (seenQuestionKeys.add("$catId/${q.id}")) {
                                pushQuestion(catId, q)
                                totalQuestions++
                            }
                        }
                        markComplete()
                        continue
                    }

                    fetchQuestionsForCategory(catId) { questions ->
                        cache[catId] = questions
                        questions.forEach { q ->
                            if (seenQuestionKeys.add("$catId/${q.id}")) {
                                pushQuestion(catId, q)
                                totalQuestions++
                            }
                        }
                        Log.d(TAG, "Category '$catId': ${questions.size} questions")
                        markComplete()
                    }
                }
            }
            .addOnFailureListener { e ->
                Log.e(TAG, "Category fetch failed: ${e.message}")
                isLoadingAll = false
                nativeQuizLoadFailed(e.message ?: "Category fetch failed")
            }
    }

    /**
     * Fetch one specific category (used for targeted refresh).
     */
    fun fetchCategory(categoryId: String, forceRefresh: Boolean = false) {
        if (!forceRefresh && cache.containsKey(categoryId)) {
            cache[categoryId]?.forEach { q -> pushQuestion(categoryId, q) }
            return
        }
        fetchQuestionsForCategory(categoryId) { questions ->
            cache[categoryId] = questions
            questions.forEach { q -> pushQuestion(categoryId, q) }
            nativeQuizLoadComplete(1, questions.size)
        }
    }

    private fun fetchQuestionsForCategory(
        categoryId: String,
        attempt: Int = 0,
        onDone: (List<QuizQuestion>) -> Unit
    ) {
        db.collection(CATEGORIES_COLLECTION)
            .document(categoryId)
            .collection(QUESTIONS_SUBCOLLECTION)
            .get()
            .addOnSuccessListener { qSnapshot ->
                val seenTexts = HashSet<String>()
                val questions = qSnapshot.documents.mapNotNull { doc ->
                    try {
                        val text = doc.getString("text")?.trim()?.takeIf { it.isNotEmpty() }
                            ?: return@mapNotNull null
                        @Suppress("UNCHECKED_CAST")
                        val options = (doc.get("options") as? List<*>)?.mapNotNull { it as? String }
                            ?.map { it.trim() }
                            ?.filter { it.isNotEmpty() }
                            ?: emptyList()
                        if (options.size < 4) return@mapNotNull null  // skip malformed

                        val correctIndex = (doc.get("correctIndex") as? Long)?.toInt() ?: 0
                        if (correctIndex !in 0..3) return@mapNotNull null
                        val duplicateKey = text.lowercase()
                        if (!seenTexts.add(duplicateKey)) return@mapNotNull null
                        val explanation  = doc.getString("explanation") ?: ""
                        val hint         = doc.getString("hint") ?: ""

                        QuizQuestion(doc.id, text, options.take(4), correctIndex, explanation, hint)
                    } catch (e: Exception) {
                        Log.w(TAG, "Skipping malformed question ${doc.id}: ${e.message}")
                        null
                    }
                }
                onDone(questions)
            }
            .addOnFailureListener { e ->
                Log.w(TAG, "Failed to fetch questions for '$categoryId': ${e.message}")
                if (attempt == 0) fetchQuestionsForCategory(categoryId, attempt + 1, onDone)
                else onDone(emptyList())
            }
    }

    private fun pushQuestion(categoryId: String, q: QuizQuestion) {
        val opts = q.options + List(maxOf(0, 4 - q.options.size)) { "" }  // pad to 4
        nativeAddQuestion(
            categoryId, q.id,
            q.text,
            opts[0], opts[1], opts[2], opts[3],
            q.correctIndex.coerceIn(0, 3),
            q.explanation, q.hint
        )
    }
}
