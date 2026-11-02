//
// Google Play Billing bridge (C++ side).
// Mirrors the currency.h pattern: thin C++ helpers that call into the Kotlin
// BillingManager via JNI, plus cached state pushed back from Kotlin.
//
#pragma once
#include <string>

// Launch the Play purchase flow for a product id (e.g. "gems_tier1", "starter_pack").
void Billing_purchase(const std::string& productId);

// Localized price string for a product ("$0.99"), or "" if not loaded yet.
std::string Billing_getPrice(const std::string& productId);

// Whether the one-time starter pack is already owned (hide its home button).
bool Billing_isStarterOwned();
