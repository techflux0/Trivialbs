//
// Created by Flux on 10/06/2026.
//

#pragma once
#include <string>

// slot: 0 = coins, 1 = gems
void Currency_spend(int slot, int amount);
void Currency_award(int slot, int amount);
void Currency_claimDailyReward(int day);
void Currency_claimAllDailyRewards();
void Currency_getDailyRewardState(int& eligibleThrough, int& claimedMask, long long& secondsUntilNext);
void Currency_awardQuizProgress(int correct, int total, bool won, int matchScore = 0);
bool Currency_isCategoryUnlocked(const std::string& categoryId);
void Currency_unlockCategory(const std::string& categoryId, int coins, int gems);
// Result of the latest unlock request for this category: 0 = pending/none, 1 = unlocked, 2 = failed.
int  Currency_unlockStatus(const std::string& categoryId);

// Engagement (daily goals / lucky chest / streak) persistence, implemented via Kotlin.
void Engagement_saveToCloud(const std::string& blob);
// Pays a reward and stores `blob` in ONE atomic cloud commit; `key` makes it idempotent.
void Engagement_claimToCloud(const std::string& key, int coins, int gems, const std::string& blob);
