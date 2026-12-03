#include "../include/WantedPresentation.h"
#include <cstdio>

int RunWantedPresentationTests() {
    using namespace keybinder;
    int checks = 0, failures = 0;
    auto check = [&](bool value) { ++checks; if (!value) { ++failures; std::printf("[FAIL] WantedPresentation check %d\n", checks); } };
    for (int points : {1, 6, 19, 20, 29}) check(WantedPointsRgb(points) == 0x0066DD66u);
    for (int points : {30, 31, 39}) check(WantedPointsRgb(points) == 0x00FFAA33u);
    for (int points : {40, 41, 100, 1000}) check(WantedPointsRgb(points) == 0x00FF3030u);
    check(BuildWantedOverlayLine("SchweineBacke", 1, 4, 40, 3)
        == "SchweineBacke (1) - WP-Level: 4 - WPS: 40 - Taten: 3");
    check(BuildWantedOverlayLine("GebriL", 0, 0, 6, 1)
        == "GebriL (0) - WP-Level: 0 - WPS: 6 - Taten: 1");
    check(BuildWantedOverlayLine("Other_Name", {}, {}, 20, {})
        == "Other_Name (?) - WP-Level: - - WPS: 20 - Taten: -");
    check(BuildWantedOverlayLine("ID", 1004, 0, 30, 0)
        == "ID (?) - WP-Level: 0 - WPS: 30 - Taten: 0");
    check(WantedNumber(-1) == "-");
    std::printf("WantedPresentationTests: %d checks, %d failures\n", checks, failures);
    return failures;
}
