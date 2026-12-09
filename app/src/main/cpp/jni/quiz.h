#pragma once
// C++ → Kotlin bridge: re-fetch the quiz fresh from Firestore, bypassing the
// Kotlin in-memory cache. Called at the start of each match so every game pulls
// a brand-new pool. No-op (logs) if the repository hasn't been registered yet.
void Quiz_requestFreshFetch();
int Quiz_getDailySprintBest(const std::string& dateKey);
void Quiz_saveDailySprintBest(const std::string& dateKey, int score);
bool Quiz_claimDailySprintReward(const std::string& dateKey);
