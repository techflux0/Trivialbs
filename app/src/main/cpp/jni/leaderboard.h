#pragma once
// C++ → Kotlin bridge for the leaderboard.
// Triggers LeaderboardRepository.fetchLeaderboard() so the refresh button
// actually re-queries Firestore (not just re-reads the local cache).
void Leaderboard_requestRefresh();
