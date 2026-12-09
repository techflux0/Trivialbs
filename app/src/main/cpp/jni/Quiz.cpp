//
// Created by Flux on 10/06/2026.
//

#include <jni.h>
#include <string>
#include <android/log.h>
#include <sqlite3.h>
#include <mutex>
#include "engine/core/QuizManager.h"
#include "quiz.h"

#define LOG_TAG "QuizJNI"
#define LOGD(...) __android_log_print(ANDROID_LOG_DEBUG, LOG_TAG, __VA_ARGS__)
#define LOGE(...) __android_log_print(ANDROID_LOG_ERROR, LOG_TAG, __VA_ARGS__)

extern JavaVM* g_jvm;
static jobject gQuizRepo = nullptr;
static sqlite3* gQuizDb = nullptr;
static std::mutex gQuizDbMutex;

static void quizDbExec(const char* sql) {
    if (!gQuizDb) return;
    char* error = nullptr;
    if (sqlite3_exec(gQuizDb, sql, nullptr, nullptr, &error) != SQLITE_OK) {
        LOGE("SQLite error: %s", error ? error : "unknown");
        sqlite3_free(error);
    }
}

static void quizDbInsert(const std::string& category, const std::string& id,
                         const std::string& text, const std::string options[4],
                         int correct, const std::string& explanation, const std::string& hint) {
    if (!gQuizDb) return;
    sqlite3_stmt* stmt = nullptr;
    const char* sql = "INSERT OR REPLACE INTO questions(category_id,question_id,text,opt0,opt1,opt2,opt3,correct_index,explanation,hint) VALUES(?,?,?,?,?,?,?,?,?,?)";
    if (sqlite3_prepare_v2(gQuizDb, sql, -1, &stmt, nullptr) != SQLITE_OK) return;
    sqlite3_bind_text(stmt,1,category.c_str(),-1,SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt,2,id.c_str(),-1,SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt,3,text.c_str(),-1,SQLITE_TRANSIENT);
    for (int i=0;i<4;i++) sqlite3_bind_text(stmt,4+i,options[i].c_str(),-1,SQLITE_TRANSIENT);
    sqlite3_bind_int(stmt,8,correct);
    sqlite3_bind_text(stmt,9,explanation.c_str(),-1,SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt,10,hint.c_str(),-1,SQLITE_TRANSIENT);
    if (sqlite3_step(stmt) != SQLITE_DONE) LOGE("Could not cache quiz question: %s", sqlite3_errmsg(gQuizDb));
    sqlite3_finalize(stmt);
}

static JNIEnv* quizAcquireEnv(bool& attached) {
    if (!g_jvm) return nullptr;
    JNIEnv* env = nullptr;
    attached = false;
    if (g_jvm->GetEnv(reinterpret_cast<void**>(&env), JNI_VERSION_1_6) == JNI_EDETACHED) {
        if (g_jvm->AttachCurrentThread(&env, nullptr) == JNI_OK) attached = true;
        else env = nullptr;
    }
    return env;
}

// Called from the quiz scenes at the start of each match.
void Quiz_requestFreshFetch() {
    if (!gQuizRepo) { LOGE("fresh fetch before quiz repo registered"); return; }
    bool att = false;
    JNIEnv* env = quizAcquireEnv(att);
    if (!env) return;
    jclass cls = env->GetObjectClass(gQuizRepo);
    jmethodID m = env->GetMethodID(cls, "requestFreshQuiz", "()V");
    if (m) env->CallVoidMethod(gQuizRepo, m);
    env->DeleteLocalRef(cls);
    if (att) g_jvm->DetachCurrentThread();
}

int Quiz_getDailySprintBest(const std::string& dateKey) {
    std::lock_guard<std::mutex> lock(gQuizDbMutex);
    if (!gQuizDb) return 0;
    sqlite3_stmt* stmt = nullptr;
    int score = 0;
    if (sqlite3_prepare_v2(gQuizDb, "SELECT best_score FROM daily_sprint WHERE date_key=?", -1, &stmt, nullptr) == SQLITE_OK) {
        sqlite3_bind_text(stmt, 1, dateKey.c_str(), -1, SQLITE_TRANSIENT);
        if (sqlite3_step(stmt) == SQLITE_ROW) score = sqlite3_column_int(stmt, 0);
    }
    if (stmt) sqlite3_finalize(stmt);
    return score;
}

bool Quiz_claimDailySprintReward(const std::string& dateKey) {
    std::lock_guard<std::mutex> lock(gQuizDbMutex);
    if (!gQuizDb) return false;
    sqlite3_stmt* stmt = nullptr;
    const char* sql = "UPDATE daily_sprint SET rewarded=1 WHERE date_key=? AND rewarded=0";
    bool claimed = false;
    if (sqlite3_prepare_v2(gQuizDb, sql, -1, &stmt, nullptr) == SQLITE_OK) {
        sqlite3_bind_text(stmt, 1, dateKey.c_str(), -1, SQLITE_TRANSIENT);
        if (sqlite3_step(stmt) == SQLITE_DONE) claimed = sqlite3_changes(gQuizDb) == 1;
    }
    if (stmt) sqlite3_finalize(stmt);
    return claimed;
}

extern "C" {

JNIEXPORT jboolean JNICALL
Java_com_linbytestudios_trivia_firebase_QuizRepository_nativeInitQuizDatabase(
        JNIEnv* env, jclass, jstring path) {
    const char* file = env->GetStringUTFChars(path, nullptr);
    if (!file) return JNI_FALSE;
    std::lock_guard<std::mutex> lock(gQuizDbMutex);
    if (gQuizDb) sqlite3_close(gQuizDb);
    gQuizDb = nullptr;
    int rc = sqlite3_open(file, &gQuizDb);
    env->ReleaseStringUTFChars(path, file);
    if (rc != SQLITE_OK) { LOGE("SQLite open failed: %s", gQuizDb ? sqlite3_errmsg(gQuizDb) : "no db"); return JNI_FALSE; }
    quizDbExec("PRAGMA journal_mode=WAL;");
    quizDbExec("CREATE TABLE IF NOT EXISTS questions(category_id TEXT NOT NULL,question_id TEXT NOT NULL,text TEXT NOT NULL,opt0 TEXT NOT NULL,opt1 TEXT NOT NULL,opt2 TEXT NOT NULL,opt3 TEXT NOT NULL,correct_index INTEGER NOT NULL,explanation TEXT,hint TEXT,PRIMARY KEY(category_id,question_id));");
    quizDbExec("CREATE TABLE IF NOT EXISTS cache_meta(id INTEGER PRIMARY KEY CHECK(id=1),complete INTEGER NOT NULL DEFAULT 0);");
    quizDbExec("INSERT OR IGNORE INTO cache_meta(id,complete) VALUES(1,0);");
    quizDbExec("CREATE TABLE IF NOT EXISTS reward_claims(account_id TEXT NOT NULL,claim_key TEXT NOT NULL,kind TEXT NOT NULL,item_id TEXT NOT NULL,coins INTEGER NOT NULL,gems INTEGER NOT NULL,claimed_at_ms INTEGER NOT NULL,cycle_start_at_ms INTEGER NOT NULL DEFAULT 0,PRIMARY KEY(account_id,claim_key));");
    quizDbExec("CREATE TABLE IF NOT EXISTS daily_sprint(date_key TEXT PRIMARY KEY,best_score INTEGER NOT NULL DEFAULT 0,rewarded INTEGER NOT NULL DEFAULT 0);");
    return JNI_TRUE;
}

} // extern "C"

void Quiz_saveDailySprintBest(const std::string& dateKey, int score) {
    std::lock_guard<std::mutex> lock(gQuizDbMutex);
    if (!gQuizDb) return;
    sqlite3_stmt* stmt = nullptr;
    const char* sql = "INSERT INTO daily_sprint(date_key,best_score) VALUES(?,?) ON CONFLICT(date_key) DO UPDATE SET best_score=MAX(best_score,excluded.best_score)";
    if (sqlite3_prepare_v2(gQuizDb, sql, -1, &stmt, nullptr) == SQLITE_OK) {
        sqlite3_bind_text(stmt, 1, dateKey.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_int(stmt, 2, score);
        sqlite3_step(stmt);
    }
    if (stmt) sqlite3_finalize(stmt);
}

extern "C" {

JNIEXPORT jboolean JNICALL
Java_com_linbytestudios_trivia_firebase_QuizRepository_nativeHasCachedQuizData(JNIEnv*, jclass) {
    std::lock_guard<std::mutex> lock(gQuizDbMutex);
    if (!gQuizDb) return JNI_FALSE;
    sqlite3_stmt* stmt = nullptr;
    bool ready = false;
    if (sqlite3_prepare_v2(gQuizDb,"SELECT complete FROM cache_meta WHERE id=1",-1,&stmt,nullptr)==SQLITE_OK && sqlite3_step(stmt)==SQLITE_ROW)
        ready = sqlite3_column_int(stmt,0)==1;
    if (stmt) sqlite3_finalize(stmt);
    if (!ready) return JNI_FALSE;
    if (sqlite3_prepare_v2(gQuizDb,"SELECT COUNT(*) FROM questions",-1,&stmt,nullptr)!=SQLITE_OK) return JNI_FALSE;
    ready = sqlite3_step(stmt)==SQLITE_ROW && sqlite3_column_int(stmt,0)>0;
    sqlite3_finalize(stmt);
    return ready ? JNI_TRUE : JNI_FALSE;
}

JNIEXPORT jintArray JNICALL
Java_com_linbytestudios_trivia_firebase_QuizRepository_nativeLoadCachedQuizData(JNIEnv* env, jclass) {
    std::lock_guard<std::mutex> lock(gQuizDbMutex);
    if (!gQuizDb) return nullptr;
    QuizManager::getInstance().clear();
    sqlite3_stmt* stmt = nullptr;
    const char* sql="SELECT category_id,question_id,text,opt0,opt1,opt2,opt3,correct_index,explanation,hint FROM questions ORDER BY category_id,question_id";
    if (sqlite3_prepare_v2(gQuizDb,sql,-1,&stmt,nullptr)!=SQLITE_OK) return nullptr;
    int total=0;
    while (sqlite3_step(stmt)==SQLITE_ROW) {
        auto str=[&](int col){ const auto* v=sqlite3_column_text(stmt,col); return v ? std::string(reinterpret_cast<const char*>(v)) : std::string(); };
        QuizManager::getInstance().addQuestion(str(0),str(1),str(2),str(3),str(4),str(5),str(6),sqlite3_column_int(stmt,7),str(8),str(9));
        total++;
    }
    sqlite3_finalize(stmt);
    QuizManager::getInstance().setLoaded(total>0);
    long long cats=0;
    if (sqlite3_prepare_v2(gQuizDb,"SELECT COUNT(DISTINCT category_id) FROM questions",-1,&stmt,nullptr)==SQLITE_OK && sqlite3_step(stmt)==SQLITE_ROW) cats=sqlite3_column_int64(stmt,0);
    if (stmt) sqlite3_finalize(stmt);
    jint values[2]={static_cast<jint>(cats),total};
    jintArray out=env->NewIntArray(2); env->SetIntArrayRegion(out,0,2,values); return out;
}

JNIEXPORT void JNICALL
Java_com_linbytestudios_trivia_firebase_QuizRepository_nativeBeginQuizFetch(JNIEnv*, jclass) {
    std::lock_guard<std::mutex> lock(gQuizDbMutex);
    quizDbExec("BEGIN IMMEDIATE; DELETE FROM questions; UPDATE cache_meta SET complete=0 WHERE id=1; COMMIT;");
}

JNIEXPORT void JNICALL
Java_com_linbytestudios_trivia_MainActivity_nativeRegisterQuizRepo(
        JNIEnv* env, jobject, jobject repo) {
    if (gQuizRepo) env->DeleteGlobalRef(gQuizRepo);
    gQuizRepo = env->NewGlobalRef(repo);
    LOGD("QuizRepository registered");
}

JNIEXPORT void JNICALL
Java_com_linbytestudios_trivia_firebase_QuizRepository_nativeClearQuizData(
        JNIEnv*, jclass) {
    QuizManager::getInstance().clear();
    LOGD("Quiz data cleared");
}

JNIEXPORT void JNICALL
Java_com_linbytestudios_trivia_firebase_QuizRepository_nativeAddQuestion(
        JNIEnv* env, jclass,
        jstring categoryId, jstring questionId,
        jstring text,
        jstring option0, jstring option1, jstring option2, jstring option3,
        jint correctIndex,
        jstring explanation, jstring hint) {

    auto getStr = [&](jstring s) -> std::string {
        if (!s) return "";
        const char* c = env->GetStringUTFChars(s, nullptr);
        std::string r = c ? std::string(c) : "";
        if (c) env->ReleaseStringUTFChars(s, c);
        return r;
    };

    QuizManager::getInstance().addQuestion(
            getStr(categoryId), getStr(questionId),
            getStr(text),
            getStr(option0), getStr(option1),
            getStr(option2), getStr(option3),
            static_cast<int>(correctIndex),
            getStr(explanation), getStr(hint));
    const std::string cat=getStr(categoryId), id=getStr(questionId), qtext=getStr(text);
    const std::string options[4]={getStr(option0),getStr(option1),getStr(option2),getStr(option3)};
    {
        std::lock_guard<std::mutex> lock(gQuizDbMutex);
        quizDbInsert(cat,id,qtext,options,static_cast<int>(correctIndex),getStr(explanation),getStr(hint));
    }
}

JNIEXPORT void JNICALL
Java_com_linbytestudios_trivia_firebase_QuizRepository_nativeQuizLoadComplete(
        JNIEnv*, jclass, jint totalCategories, jint totalQuestions) {
    { std::lock_guard<std::mutex> lock(gQuizDbMutex); quizDbExec("UPDATE cache_meta SET complete=1 WHERE id=1;"); }
    QuizManager::getInstance().setLoaded(true);
    LOGD("Quiz load complete: %d categories, %d questions",
         (int)totalCategories, (int)totalQuestions);
}

JNIEXPORT void JNICALL
Java_com_linbytestudios_trivia_firebase_QuizRepository_nativeQuizLoadFailed(
        JNIEnv* env, jclass, jstring error) {
    const char* c = env->GetStringUTFChars(error, nullptr);
    if (c) {
        QuizManager::getInstance().setError(std::string(c));
        LOGE("Quiz load failed: %s", c);
        env->ReleaseStringUTFChars(error, c);
    }
}

} // extern "C"
