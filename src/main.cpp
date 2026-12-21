#ifdef __SWITCH__
#include <switch.h>
#include <borealis.hpp>
#include <cstdlib>
#include "diagnostics.h"
#include "app/runtime_context.h"
#include "platform/network_worker.h"
#include "ui/applet_mode_activity.h"
#include "ui/platform_activity.h"
#include "ui/poster_loader.h"
#include "ui/i18n.h"
#include "ui/ui_style.h"
#include "ui/release_install.h"
#include "ui/intro_activity.h"

extern "C" void lunarnxReleaseRomfs(void);

namespace {

s32 selectAllowedSwitchCore(u64 affinityMask, int ordinal) {
    s32 lastAllowedCore = -1;

    for (s32 core = 0; core < 4; core++) {
        if ((affinityMask & (1ULL << core)) == 0) {
            continue;
        }

        lastAllowedCore = core;
        if (ordinal == 0) {
            return core;
        }

        ordinal--;
    }

    return lastAllowedCore;
}

void preferSwitchCore(int ordinal) {
    s32 preferredCore = -1;
    u64 affinityMask = 0;

    if (R_FAILED(svcGetThreadCoreMask(&preferredCore, &affinityMask, CUR_THREAD_HANDLE))) {
        return;
    }

    s32 targetCore = selectAllowedSwitchCore(affinityMask, ordinal);
    if (targetCore >= 0 && targetCore != preferredCore) {
        svcSetThreadCoreMask(CUR_THREAD_HANDLE, targetCore, static_cast<u32>(affinityMask));
    }
}

bool hasFullApplicationResources(AppletType type) {
    return type == AppletType_Application ||
        type == AppletType_SystemApplication;
}

} // namespace

int main(int argc, char* argv[]) {
    if (argc > 0) lunar::app::setRunningNroPath(argv[0]);
    lunar::app::initializeInstallation(lunar::app::runningNroPath());
    lunar::persistentEventLog("main", "begin argc=%d version=%s", argc, LUNARNX_VERSION);


    // Keep the Switch startup path aligned with Moonlight-Switch.
    appletInitializeGamePlayRecording();
    appletSetWirelessPriorityMode(AppletWirelessPriorityMode_OptimizedForWlan);
    preferSwitchCore(0);
    svcSetThreadPriority(CUR_THREAD_HANDLE, 0x20);
    lunar::diagnosticLog("main", "switch thread/app settings done");

    brls::Logger::setLogLevel(brls::LogLevel::LOG_DEBUG);

    lunar::ui::configureAppLocale();
    lunar::persistentEventLog("main", "borealis init begin");
    if (!brls::Application::init()) {
        lunar::persistentEventLog("main", "borealis init failed");
        brls::Logger::error("Unable to init Borealis application");
        return EXIT_FAILURE;
    }
    lunar::persistentEventLog("main", "borealis init done");
    lunar::ui::installLunarTheme();
    lunar::persistentEventLog("main", "createWindow begin");
    brls::Application::createWindow("Xphere");
    brls::Application::getPlatform()->setThemeVariant(brls::ThemeVariant::DARK);
    brls::Application::setGlobalQuit(false);
    brls::Application::setFPSStatus(false);
    brls::Application::getExitEvent()->subscribe([]() {
        // Borealis destroys every Activity immediately after this event. Stop
        // raw-view poster work first, then wait for the remaining detached
        // workers so none can enqueue UI work against destroyed platform state.
        lunar::persistentEventLog("main", "application worker shutdown begin");
        lunar::ui::PosterLoader::instance().shutdown();
        lunar::platform::shutdownNetworkWorkers();
        lunar::persistentEventLog("main", "application worker shutdown complete");
    });
    lunar::persistentEventLog("main", "createWindow done");

    lunar::persistentEventLog("main", "push root activity begin");
    const AppletType applet_type = appletGetAppletType();
    if (hasFullApplicationResources(applet_type)) {
        // Keep a lightweight return screen for Back, cancelled login and sign-out.
        auto* entry = new lunar::ui::PlatformActivity();
        brls::Application::pushActivity(entry, brls::TransitionAnimation::NONE);
        auto enter = [entry] { entry->openXbox(); };
        if (lunar::ui::immersion().intro)
            brls::Application::pushActivity(new lunar::ui::IntroActivity(enter), brls::TransitionAnimation::NONE);
        else enter();
    } else {
        lunar::diagnosticLog("main",
            "blocking limited launch mode applet_type=%d", applet_type);
        brls::Application::pushActivity(new lunar::ui::AppletModeActivity());
    }
    lunar::persistentEventLog("main", "push root activity done");

    lunar::persistentEventLog("main", "mainLoop begin");
    while (brls::Application::mainLoop()) {}
    lunar::persistentEventLog("main", "mainLoop end");
    lunar::ui::menuAudio().stop();
    lunar::platform::shutdownNetworkWorkers();
    const auto& pending=lunar::ui::pendingRelease();
    bool replacement_ok = pending.path.empty();
    if (!pending.path.empty()) {
        lunarnxReleaseRomfs();
        if (lunar::ui::verifyStagedRelease(pending.path+".new",pending.digest)) {
            const auto result=lunar::ui::replaceStagedRelease(pending.path);
            replacement_ok = result == lunar::ui::ReleaseReplace::Installed;
            lunar::persistentEventLog("updater","exit replacement result=%d errno=%d",static_cast<int>(result),errno);
        } else {
            lunar::persistentEventLog("updater","exit replacement skipped: staged verification failed");
        }
    }

    const auto& restart=lunar::ui::releaseRestartPath();
    if (replacement_ok && !restart.empty()) {
        // Same supported hbloader handoff as the developer updater. No system reboot.
        envSetNextLoad(restart.c_str(), restart.c_str());
        lunar::persistentEventLog("updater","requested NRO relaunch");
    }
    return EXIT_SUCCESS;
}
#else
#include <cstdio>
int main(int argc, char* argv[]) {
    printf("[LunarNX] Desktop test mode\n");
    printf("  Run: ./build/pc/LunarNX_Test <command>\n");
    return 0;
}
#endif
