#include "../include/OnlineDataManager.h"

#include "../include/Logger.h"

#include <algorithm>
#include <cctype>
#include <limits>
#include <unordered_map>
#include <unordered_set>

namespace keybinder {

namespace {

constexpr const char* kPlayersApiUrl = "https://nova-legacy.de/api/players/online";

// ---------------------------------------------------------------------------
// Case-insensitive ASCII comparison
// ---------------------------------------------------------------------------
std::string ToLowerAscii(std::string value) {
    std::transform(value.begin(), value.end(), value.begin(), [](unsigned char ch) {
        return static_cast<char>(std::tolower(ch));
    });
    return value;
}

bool CaseInsensitiveEqual(const std::string& a, const std::string& b) {
    if (a.size() != b.size()) {
        return false;
    }
    for (std::size_t i = 0; i < a.size(); ++i) {
        if (std::tolower(static_cast<unsigned char>(a[i])) !=
            std::tolower(static_cast<unsigned char>(b[i]))) {
            return false;
        }
    }
    return true;
}

// ---------------------------------------------------------------------------
// Faction alias table — matched case-insensitively
// LSPD = {"lspd", "los santos police department", "police department"}
// Army = {"army", "national guard", "san andreas army"}
// Fire Department = {"fire department", "feuerwehr", "lsfd"}
// Red County Brotherhood = {"red county brotherhood", "rcb"}
// ---------------------------------------------------------------------------
struct FactionAlias {
    const char* canonicalName;
    const char* aliases[6]; // terminated by nullptr
};

constexpr FactionAlias kFactionAliases[] = {
    {"LSPD",              {"lspd", "sapd", "los santos police department", "san andreas police department", "police department", nullptr}},
    {"Army",              {"army", "national guard", "san andreas army", nullptr}},
    {"Fire Department",   {"fire department", "feuerwehr", "lsfd", nullptr}},
    {"Red County Brotherhood", {"red county brotherhood", "rcb", "redcounty brotherhood", nullptr}},
};

// Canonical faction ordering for bucket output
constexpr const char* kFactionOrder[] = {"LSPD", "Army", "Fire Department", "Red County Brotherhood"};
constexpr int kFactionOrderCount = static_cast<int>(sizeof(kFactionOrder) / sizeof(kFactionOrder[0]));

// Freedom Front — case-insensitive, never emitted as a gang bucket
constexpr const char* kFreedomFrontAliases[] = {
    "freedom front",
    // Any other casing is handled by ToLowerAscii comparison
};

bool IsFreedomFrontLower(const std::string& lowerGang) {
    for (const char* alias : kFreedomFrontAliases) {
        if (alias == nullptr) break;
        if (lowerGang == alias) {
            return true;
        }
    }
    return false;
}

// ---------------------------------------------------------------------------
// Case-insensitive string comparison for sorting
// ---------------------------------------------------------------------------
bool CaseInsensitiveLess(const std::string& a, const std::string& b) {
    const std::size_t minLen = (std::min)(a.size(), b.size());
    for (std::size_t i = 0; i < minLen; ++i) {
        const unsigned char ca = std::tolower(static_cast<unsigned char>(a[i]));
        const unsigned char cb = std::tolower(static_cast<unsigned char>(b[i]));
        if (ca < cb) return true;
        if (ca > cb) return false;
    }
    return a.size() < b.size();
}

// Zivilisten is always first gang bucket, then ascending
bool GangBucketOrder(const OnlineBucketSummary& a, const OnlineBucketSummary& b) {
    if (a.bucketName == "Zivilisten") return true;
    if (b.bucketName == "Zivilisten") return false;
    return CaseInsensitiveLess(a.bucketName, b.bucketName);
}

bool TryExtractUpdatedAtMs(const std::string& response, int& outUpdatedAtMs) {
    outUpdatedAtMs = 0;

    const std::string key = "\"updatedAt\"";
    const std::size_t keyPos = response.find(key);
    if (keyPos == std::string::npos) {
        return false;
    }

    const std::size_t colonPos = response.find(':', keyPos + key.size());
    if (colonPos == std::string::npos) {
        return false;
    }

    std::size_t valuePos = colonPos + 1;
    while (valuePos < response.size() && std::isspace(static_cast<unsigned char>(response[valuePos]))) {
        ++valuePos;
    }

    bool negative = false;
    if (valuePos < response.size() && response[valuePos] == '-') {
        negative = true;
        ++valuePos;
    }

    const std::size_t digitsStart = valuePos;
    while (valuePos < response.size() && std::isdigit(static_cast<unsigned char>(response[valuePos]))) {
        ++valuePos;
    }

    if (digitsStart == valuePos) {
        return false;
    }

    long long parsedValue = 0;
    try {
        parsedValue = std::stoll(response.substr(digitsStart, valuePos - digitsStart));
    } catch (...) {
        return false;
    }

    if (negative) {
        parsedValue = -parsedValue;
    }

    if (parsedValue < static_cast<long long>((std::numeric_limits<int>::min)())
        || parsedValue > static_cast<long long>((std::numeric_limits<int>::max)())) {
        return false;
    }

    outUpdatedAtMs = static_cast<int>(parsedValue);
    return true;
}

} // namespace

// ---------------------------------------------------------------------------
// OnlineDataManager lifecycle
// ---------------------------------------------------------------------------
OnlineDataManager::OnlineDataManager() = default;

OnlineDataManager::~OnlineDataManager() {
    Shutdown();
}

void OnlineDataManager::Initialize() {
    Shutdown();

    {
        std::lock_guard<std::mutex> lock(snapshotMutex_);
        snapshot_ = OnlineSnapshot{};
        wantedTracker_.Reset();
        hasSuccessfulSnapshot_ = false;
        lastFetchSucceeded_ = false;
    }

    running_.store(true);
    workerThread_ = std::thread(&OnlineDataManager::WorkerLoop, this);
}

void OnlineDataManager::Shutdown() {
    running_.store(false);
    if (workerThread_.joinable()) {
        workerThread_.join();
    }
    std::lock_guard<std::mutex> lock(snapshotMutex_);
    wantedTracker_.Reset();
}

void OnlineDataManager::UpdateSettings(bool enabled, const std::string& localPlayerName) {
    std::lock_guard<std::mutex> lock(stateMutex_);
    onlineEnabled_ = enabled;
    localPlayerName_ = localPlayerName;
}

// ---------------------------------------------------------------------------
// UpdateFromPlayers — normalize raw API data into canonical snapshot
// ---------------------------------------------------------------------------
void OnlineDataManager::UpdateFromPlayers(const std::vector<OnlinePlayerInfo>& rawPlayers,
                                          int updatedAtMs,
                                          const std::string& localPlayerName) {
    // Normalize all players
    std::vector<OnlinePlayer> normalized;
    normalized.reserve(rawPlayers.size());
    for (const auto& raw : rawPlayers) {
        normalized.push_back(NormalizePlayer(raw));
    }

    // Build buckets
    std::vector<OnlineBucketSummary> factionBuckets;
    std::vector<OnlineBucketSummary> gangBuckets;
    BuildBuckets(normalized, factionBuckets, gangBuckets);

    // Resolve local affiliation
    OnlineAffiliation localAffil = ResolveLocalAffiliation(normalized, localPlayerName);

    // Build snapshot
    OnlineSnapshot snap;
    snap.fetchStatus = OnlineFetchStatus::Live;
    snap.snapshotTime = std::chrono::steady_clock::now();
    snap.totalPlayers = static_cast<int>(normalized.size());
    snap.updatedAtMs = updatedAtMs;
    snap.factionBuckets = std::move(factionBuckets);
    snap.gangBuckets = std::move(gangBuckets);
    snap.players = std::move(normalized);
    snap.localAffiliation = std::move(localAffil);

    std::lock_guard<std::mutex> lock(snapshotMutex_);
    snapshot_ = std::move(snap);
    wantedComparisonCached_ = false;
    hasSuccessfulSnapshot_ = true;
    lastFetchSucceeded_ = true;
}

OnlineSnapshot OnlineDataManager::GetSnapshotCopy() const {
    std::lock_guard<std::mutex> lock(snapshotMutex_);
    return BuildWantedSnapshotLocked(WantedListTracker::Clock::now());
}

void OnlineDataManager::SetWantedSession(const std::string& identity) {
    std::lock_guard<std::mutex> lock(snapshotMutex_);
    wantedTracker_.SetSession(identity);
}

bool OnlineDataManager::ObserveWantedServerChat(const std::string& text, WantedListTracker::Clock::time_point now) {
    std::lock_guard<std::mutex> lock(snapshotMutex_);
    return wantedTracker_.ObserveServerChat(text, now);
}

bool OnlineDataManager::NeedsWantedRefresh(WantedListTracker::Clock::time_point now) const {
    std::lock_guard<std::mutex> lock(snapshotMutex_);
    // A server list expires even when all fields are populated: the number of
    // offences can change independently of the points exposed by the API.
    // Even an empty list must expire. API wanted data may be absent or lag;
    // treating an empty API snapshot as proof forever hides newly issued
    // wanteds. The existing WantedRefresh cooldown and busy checks still
    // bound requests and avoid interfering with dialogs.
    if (!wantedTracker_.IsLive(now)) return true;
    if (ResolveFetchStatusLocked() != OnlineFetchStatus::Live ||
        snapshot_.snapshotTime <= wantedTracker_.UpdatedAt()) return false;

    if (wantedComparisonCached_ && wantedComparisonRevision_ == wantedTracker_.Revision()
        && wantedComparisonApiTime_ == snapshot_.snapshotTime) return wantedComparisonResult_;
    const auto cache = [&](bool result) {
        wantedComparisonCached_ = true;
        wantedComparisonRevision_ = wantedTracker_.Revision();
        wantedComparisonApiTime_ = snapshot_.snapshotTime;
        wantedComparisonResult_ = result;
        return result;
    };

    const auto& records = wantedTracker_.Records();
    std::unordered_map<std::string, const WantedRecord*> byName;
    byName.reserve(records.size());
    for (const auto& record : records)
        if (!byName.emplace(ToLowerAscii(record.name), &record).second) return cache(true);
    std::unordered_set<std::string> seen;
    seen.reserve(records.size());
    std::size_t active = 0;
    for (const auto& player : snapshot_.players) {
        if (player.wanted <= 0) continue;
        ++active;
        const auto key = ToLowerAscii(player.name);
        if (!seen.insert(key).second) return cache(true);
        const auto found = byName.find(key);
        if (found == byName.end()) return cache(true);
        const auto* match = found->second;
        if (match->points != player.wanted ||
            (player.wantedLevel && *player.wantedLevel != match->level) ||
            (player.wantedCrimes && *player.wantedCrimes != match->crimes)) return cache(true);
    }
    return cache(active != records.size());
}

OnlineSnapshot OnlineDataManager::BuildWantedSnapshotLocked(WantedListTracker::Clock::time_point now) const {
    OnlineSnapshot result = snapshot_;
    // Reading a snapshot must expire old API data even if no render/update
    // caller has run RefreshFetchStatus since the last successful poll.
    result.fetchStatus = ResolveFetchStatusLocked();
    if (!wantedTracker_.IsUsable(now)) return result;
    const bool serverLive = wantedTracker_.IsLive(now);
    const auto apiStatus = result.fetchStatus;
    result.wantedOverride = true;
    result.wantedFetchStatus = serverLive ? OnlineFetchStatus::Live
        : apiStatus == OnlineFetchStatus::Live ? OnlineFetchStatus::Live : OnlineFetchStatus::Stale;
    auto findRecord = [&](const std::string& name) -> const WantedRecord* {
        const WantedRecord* match = nullptr;
        for (const auto& record : wantedTracker_.Records()) {
            if (!CaseInsensitiveEqual(record.name, name)) continue;
            if (match) return nullptr;
            match = &record;
        }
        return match;
    };
    if (!serverLive && apiStatus == OnlineFetchStatus::Live) {
        // A previous list may fill missing details only while its name, points
        // and level still agree with the newer live API. A pardon or new offence
        // must never retain an old crime count as if it were current.
        result.wantedPlayers = result.players;
        for (auto& player : result.wantedPlayers) {
            const auto* record = findRecord(player.name);
            if (!record || player.wanted != record->points
                || (player.wantedLevel && *player.wantedLevel != record->level)) continue;
            if (!player.wantedLevel) player.wantedLevel = record->level;
            if (!player.wantedCrimes) player.wantedCrimes = record->crimes;
        }
        return result;
    }
    // A just-received full server list is authoritative even if the API lags,
    // fails, or does not yet include one of these players. General API players,
    // buckets and affiliation authorization retain their original source.
    result.wantedPlayers.clear();
    result.wantedPlayers.reserve(wantedTracker_.Records().size());
    for (const auto& record : wantedTracker_.Records()) {
        OnlinePlayer player;
        player.name = record.name;
        const OnlinePlayer* match = nullptr;
        bool ambiguous = false;
        for (const auto& apiPlayer : result.players) {
            if (!CaseInsensitiveEqual(apiPlayer.name, record.name)) continue;
            if (match) { ambiguous = true; break; }
            match = &apiPlayer;
        }
        if (match && !ambiguous) player = *match;
        player.name = record.name;
        player.wanted = record.points;
        player.wantedLevel = record.level;
        player.wantedCrimes = record.crimes;
        result.wantedPlayers.push_back(std::move(player));
    }
    return result;
}

std::optional<OnlineAffiliation> OnlineDataManager::GetLiveAffiliationFor(const std::string& playerName) const {
    const auto first = playerName.find_first_not_of(" \t\r\n");
    if (first == std::string::npos) return {};
    const std::string ownName = playerName.substr(first, playerName.find_last_not_of(" \t\r\n") - first + 1);
    std::lock_guard<std::mutex> lock(snapshotMutex_);
    if (ResolveFetchStatusLocked() != OnlineFetchStatus::Live) return {};
    auto affiliation = ResolveLocalAffiliation(snapshot_.players, ownName);
    if (affiliation.name.empty()) return {};
    return affiliation;
}

// ---------------------------------------------------------------------------
// RefreshFetchStatus — recalculate Live/Stale/Offline from wall clock
// ---------------------------------------------------------------------------
void OnlineDataManager::RefreshFetchStatus() {
    std::lock_guard<std::mutex> lock(snapshotMutex_);
    snapshot_.fetchStatus = ResolveFetchStatusLocked();
}

#ifdef KEYBINDER_TESTING
void OnlineDataManager::SetSnapshotForTesting(const OnlineSnapshot& snapshot) {
    std::lock_guard<std::mutex> lock(snapshotMutex_);
    snapshot_ = snapshot;
    wantedComparisonCached_ = false;
    hasSuccessfulSnapshot_ = (snapshot.snapshotTime != std::chrono::steady_clock::time_point{});
    lastFetchSucceeded_ = hasSuccessfulSnapshot_;
}

void OnlineDataManager::PollNowForTesting() {
    PollOnce();
}

void OnlineDataManager::SetPollIntervalForTesting(std::chrono::milliseconds interval) {
    if (interval.count() < 0) {
        interval = std::chrono::milliseconds(0);
    }

    std::lock_guard<std::mutex> lock(stateMutex_);
    pollInterval_ = interval;
}
#endif

void OnlineDataManager::WorkerLoop() {
    while (running_.load()) {
        try {
            PollOnce();
        } catch (const std::exception& ex) {
            Logger::Error("[OnlineDataManager] PollOnce exception: %s", ex.what());
            ApplyFetchFailure();
        } catch (...) {
            Logger::Error("[OnlineDataManager] PollOnce exception: unknown error");
            ApplyFetchFailure();
        }

        std::chrono::milliseconds interval(10000);
        {
            std::lock_guard<std::mutex> lock(stateMutex_);
            interval = pollInterval_;
        }

        const std::chrono::milliseconds sleepStep(100);
        std::chrono::milliseconds slept(0);
        while (running_.load() && slept < interval) {
            const std::chrono::milliseconds remaining = interval - slept;
            const std::chrono::milliseconds nextSleep = remaining < sleepStep ? remaining : sleepStep;
            std::this_thread::sleep_for(nextSleep);
            slept += nextSleep;
        }
    }
}

void OnlineDataManager::PollOnce() {
    std::string localPlayerName;
    {
        std::lock_guard<std::mutex> lock(stateMutex_);
        if (!onlineEnabled_) {
            ApplyFetchFailure();
            return;
        }
        localPlayerName = localPlayerName_;
    }

    std::string body;
    std::string lastModified;
    std::string etag;
    unsigned long statusCode = 0;
    if (!httpClient_.Fetch(kPlayersApiUrl, body, std::string(), std::string(), lastModified, etag, statusCode)) {
        Logger::Warning("[OnlineDataManager] Fetch failed for %s", kPlayersApiUrl);
        ApplyFetchFailure();
        return;
    }

    if (statusCode != 200 || body.empty()) {
        Logger::Warning("[OnlineDataManager] API returned HTTP %lu for %s", statusCode, kPlayersApiUrl);
        ApplyFetchFailure();
        return;
    }

    std::vector<OnlinePlayerInfo> players;
    std::string parseError;
    if (!OnlinePlayerInfoService::ParsePlayersResponse(body, players, &parseError)) {
        Logger::Warning("[OnlineDataManager] Failed to parse online players response: %s",
                        parseError.empty() ? "unknown parse error" : parseError.c_str());
        ApplyFetchFailure();
        return;
    }

    int updatedAtMs = 0;
    TryExtractUpdatedAtMs(body, updatedAtMs);
    UpdateFromPlayers(players, updatedAtMs, localPlayerName);
}

void OnlineDataManager::ApplyFetchFailure() {
    std::lock_guard<std::mutex> lock(snapshotMutex_);
    lastFetchSucceeded_ = false;
    snapshot_.fetchStatus = ResolveFetchStatusLocked();
}

OnlineFetchStatus OnlineDataManager::ResolveFetchStatusLocked() const {
    if (!hasSuccessfulSnapshot_ || snapshot_.snapshotTime == std::chrono::steady_clock::time_point{}) {
        return OnlineFetchStatus::Offline;
    }

    OnlineFetchStatus status = ComputeFetchStatus(snapshot_.snapshotTime,
                                                  liveThresholdSeconds_,
                                                  offlineThresholdSeconds_);
    if (!lastFetchSucceeded_ && status != OnlineFetchStatus::Offline) {
        status = OnlineFetchStatus::Stale;
    }

    return status;
}

// ---------------------------------------------------------------------------
// NormalizeFaction — resolve raw faction string to canonical name
// ---------------------------------------------------------------------------
std::string OnlineDataManager::NormalizeFaction(const std::string& raw) {
    const std::string lower = ToLowerAscii(raw);

    for (const auto& entry : kFactionAliases) {
        for (int i = 0; entry.aliases[i] != nullptr; ++i) {
            if (lower == entry.aliases[i]) {
                return entry.canonicalName;
            }
        }
    }

    return {};
}

// ---------------------------------------------------------------------------
// IsFreedomFront — case-insensitive check
// ---------------------------------------------------------------------------
bool OnlineDataManager::IsFreedomFront(const std::string& gang) {
    return IsFreedomFrontLower(ToLowerAscii(gang));
}

// ---------------------------------------------------------------------------
// NormalizeGang — return canonical gang name, or empty if Freedom Front
// ---------------------------------------------------------------------------
std::string OnlineDataManager::NormalizeGang(const std::string& raw) {
    const std::string lower = ToLowerAscii(raw);

    // Freedom Front is suppressed from gang buckets entirely
    if (IsFreedomFrontLower(lower)) {
        return {};
    }

    // Return the raw gang name as-is (gangs are dynamic, not from alias table)
    return raw;
}

// ---------------------------------------------------------------------------
// NormalizePlayer — classify a single raw player
// ---------------------------------------------------------------------------
OnlinePlayer OnlineDataManager::NormalizePlayer(const OnlinePlayerInfo& raw) {
    OnlinePlayer result;
    result.id = raw.id;
    result.name = raw.name;
    result.level = raw.level;
    result.skinId = raw.skinId;
    result.hasTeamRank = raw.hasTeamRank;
    result.teamRank = raw.teamRank;
    result.wanted = raw.wanted;
    result.wantedLevel = raw.wantedLevel;
    result.wantedCrimes = raw.wantedCrimes;
    // Step 1: Player cannot simultaneously belong to both faction and gang.
    // Faction takes priority if both are present.
    if (raw.hasFaction) {
        const std::string canonical = NormalizeFaction(raw.faction);
        if (!canonical.empty()) {
            result.isFaction = true;
            result.affiliation = canonical;
            return result;
        }
    }

    // Step 2: Try gang
    if (raw.hasGang) {
        const std::string gangName = NormalizeGang(raw.gang);
        if (!gangName.empty()) {
            result.isGang = true;
            result.affiliation = gangName;
            return result;
        }
    }

    // Step 3: faction == null && gang == null maps to Zivilisten
    // Also reached when faction doesn't match known aliases and no gang.
    result.isGang = true;
    result.affiliation = "Zivilisten";
    return result;
}

// ---------------------------------------------------------------------------
// BuildBuckets — group normalized players into faction and gang summaries
// ---------------------------------------------------------------------------
void OnlineDataManager::BuildBuckets(const std::vector<OnlinePlayer>& players,
                                    std::vector<OnlineBucketSummary>& outFactionBuckets,
                                    std::vector<OnlineBucketSummary>& outGangBuckets) {
    outFactionBuckets.clear();
    outGangBuckets.clear();

    // Temporary maps: affiliation name → player names
    std::map<std::string, std::vector<std::string>> factionMap;
    std::map<std::string, std::vector<std::string>> gangMap;

    for (const auto& player : players) {
        if (player.isFaction) {
            factionMap[player.affiliation].push_back(player.name);
        } else if (player.isGang) {
            gangMap[player.affiliation].push_back(player.name);
        }
    }

    // Build faction buckets in canonical order: LSPD, Army, Fire Department
    for (int i = 0; i < kFactionOrderCount; ++i) {
        const std::string factionName(kFactionOrder[i]);
        auto it = factionMap.find(factionName);
        if (it != factionMap.end()) {
            OnlineBucketSummary bucket;
            bucket.bucketName = factionName;
            bucket.isFaction = true;
            bucket.playerCount = static_cast<int>(it->second.size());

            // Sort player names ascending case-insensitively
            std::sort(it->second.begin(), it->second.end(), CaseInsensitiveLess);
            bucket.playerNames = std::move(it->second);

            outFactionBuckets.push_back(std::move(bucket));
        }
    }

    // Also emit any faction entries not in the canonical order (future-proofing)
    for (auto& [name, names] : factionMap) {
        bool alreadyEmitted = false;
        for (int i = 0; i < kFactionOrderCount; ++i) {
            if (name == kFactionOrder[i]) {
                alreadyEmitted = true;
                break;
            }
        }
        if (!alreadyEmitted) {
            OnlineBucketSummary bucket;
            bucket.bucketName = name;
            bucket.isFaction = true;
            bucket.playerCount = static_cast<int>(names.size());
            std::sort(names.begin(), names.end(), CaseInsensitiveLess);
            bucket.playerNames = std::move(names);
            outFactionBuckets.push_back(std::move(bucket));
        }
    }

    // Build gang buckets: Zivilisten first, then ascending alphabetical
    for (auto& [name, names] : gangMap) {
        OnlineBucketSummary bucket;
        bucket.bucketName = name;
        bucket.isFaction = false;
        bucket.playerCount = static_cast<int>(names.size());

        // Sort player names ascending case-insensitively
        std::sort(names.begin(), names.end(), CaseInsensitiveLess);
        bucket.playerNames = std::move(names);

        outGangBuckets.push_back(std::move(bucket));
    }

    // Sort gang buckets: Zivilisten first, then ascending
    std::sort(outGangBuckets.begin(), outGangBuckets.end(), GangBucketOrder);
}

// ---------------------------------------------------------------------------
// ResolveLocalAffiliation
// ---------------------------------------------------------------------------
OnlineAffiliation OnlineDataManager::ResolveLocalAffiliation(const std::vector<OnlinePlayer>& players,
                                                             const std::string& localPlayerName) {
    OnlineAffiliation result;

    if (localPlayerName.empty()) {
        return result;
    }

    const std::string lowerNeedle = ToLowerAscii(localPlayerName);

    for (const auto& player : players) {
        if (ToLowerAscii(player.name) == lowerNeedle) {
            result.isFaction = player.isFaction;
            result.name = player.affiliation;
            result.teamRank = player.hasTeamRank ? player.teamRank : "";
            return result;
        }
    }

    return result;
}

// ---------------------------------------------------------------------------
// ComputeFetchStatus
// ---------------------------------------------------------------------------
OnlineFetchStatus OnlineDataManager::ComputeFetchStatus(
    const std::chrono::steady_clock::time_point& snapshotTime,
    int liveThresholdSeconds,
    int offlineThresholdSeconds) {
    const auto now = std::chrono::steady_clock::now();
    const auto elapsed = std::chrono::duration_cast<std::chrono::seconds>(now - snapshotTime).count();

    if (elapsed <= liveThresholdSeconds) {
        return OnlineFetchStatus::Live;
    }
    if (elapsed <= offlineThresholdSeconds) {
        return OnlineFetchStatus::Stale;
    }
    return OnlineFetchStatus::Offline;
}

} // namespace keybinder
