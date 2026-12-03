"""Current v0.1.4 Wanted/speed source scope; prior features stay present."""
from revision28_scope import REMOVED_LOCATE_FILES, assert_locator_removed

SPRAY_SOURCE_FILES = (
    'include/WaypointTour.h', 'src/WaypointTour.cpp', 'tests/WaypointTourTests.cpp',
    'include/SprayAccess.h', 'tests/SprayAccessTests.cpp',
    'include/SprayCatalog.h', 'src/SprayCatalog.cpp', 'tests/SprayCatalogTests.cpp',
    'include/SpraySpots.h', 'include/SpraysNavigator.h', 'src/SpraysNavigator.cpp',
    'tests/SpraysNavigatorTests.cpp', 'tests/GpsTemporaryTests.cpp',
    'include/GpsManager.h', 'src/GpsManager.cpp', 'src/Main.cpp',
    'Keybinder.vcxproj', 'tools/run_tests.bat', 'tests/KeybindTests.cpp',
)

WANTED_SOURCE_FILES = (
    'include/WantedRefresh.h', 'src/WantedRefresh.cpp', 'tests/WantedRefreshTests.cpp',
    'include/WantedListTracker.h', 'src/WantedListTracker.cpp', 'tests/WantedListTrackerTests.cpp',
    'include/WantedPresentation.h', 'tests/WantedPresentationTests.cpp',
    'include/OnlineDataManager.h', 'src/OnlineDataManager.cpp', 'tests/OnlineDataManagerTests.cpp',
    'include/OnlinePlayerInfoService.h', 'src/OnlinePlayerInfoService.cpp',
    'include/OnlineOverlayController.h', 'src/OnlineOverlayController.cpp',
    'src/OnlineOverlayRenderer.cpp', 'tests/OnlineOverlayRendererTests.cpp',
    'include/NearbyWantedLabels.h', 'src/NearbyWantedLabels.cpp', 'tests/NearbyWantedLabelsTests.cpp',
    'include/SpeedTicketFlow.h', 'src/SpeedTicketFlow.cpp', 'tests/SpeedTicketFlowTests.cpp',
    'src/SpeedTicketBridge.cpp', 'tests/StartupStatsSyncTests.cpp',
    'include/SAMPBridge.h', 'src/SAMPBridge.cpp', 'tests/SAMPBridgeTests.cpp', 'include/Version.h',
    'include/JobChatAdapter.h', 'src/JobChatAdapter.cpp',
)

def assert_sprays_sources(root):
    assert_locator_removed(root)
    for relative in SPRAY_SOURCE_FILES + WANTED_SOURCE_FILES:
        path=root/relative
        if not path.is_file() or path.is_symlink():
            raise ValueError('Spray navigation source missing or redirected: '+relative)
