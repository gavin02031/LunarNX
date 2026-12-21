#include "../src/ui/release_install.h"
#include "../src/ui/release_update_state.h"
#include <cassert>
#include <filesystem>
#include <iostream>
#include <unistd.h>
using namespace lunar::ui;
int main() {
    assert(updateBusy(UpdatePhase::Checking) && updateBusy(UpdatePhase::Applying));
    assert(!updateBusy(UpdatePhase::Ready) && !updateCanRestart(UpdatePhase::Failed));
    assert(updateCanRestart(UpdatePhase::Ready) && updateCanRestart(UpdatePhase::Deferred));
    assert(!updateCanRestart(UpdatePhase::Verifying));
    assert(updateDownloadPercent(50, 100)==50 && updateDownloadPercent(110,100)==100);
    assert(updateDownloadPercent(12,0)==-1);
    assert(releaseRestartPath().empty());

    assert(stableReleaseTag("v0.8.7") && !stableReleaseTag("v1.0.0-beta") && !stableReleaseTag("v0.9.1/.."));
    assert(nroDigest("abc")=="ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
    std::string nro(65537,'x');
    nro.replace(16,4,"NRO0");
    auto sums=nroDigest(nro)+"  LunarNX.nro\n";
    assert(releaseExpectedDigest("ignored  LunarNX.zip\n"+sums)==nroDigest(nro));
    assert(releaseExpectedDigest(nroDigest(nro)+" *LunarNX.nro\r\n")==nroDigest(nro));
    assert(releaseExpectedDigest(sums+sums).empty());
    auto dir=std::filesystem::temp_directory_path()/("lnx-update-"+std::to_string(getpid()));
    assert(std::filesystem::create_directory(dir));
    const auto path=(dir/"LunarNX.nro").string();
    assert(!installRelease(path,nro,sums));
    std::ofstream(path)<<"previous";
    assert(!installRelease(path,nro+"x",sums));
    assert(!installRelease(path,nro,""));
    assert(!verifyRelease("bad",sums));
    assert(installRelease(path,nro,sums));
    std::string previous;
    std::ifstream(path+".bak")>>previous;
    assert(previous=="previous" && std::filesystem::file_size(path)==nro.size());
    const auto stage=path+".new";
    std::ofstream(stage,std::ios::binary).write(nro.data(),nro.size());
    assert(verifyStagedRelease(stage,nroDigest(nro)));
    assert(!verifyStagedRelease(stage,nroDigest(nro+"x")));
    assert(!verifyStagedRelease(stage,""));
    // A blocked backup should leave the current NRO and verified stage intact.
    std::filesystem::remove(path+".bak");
    std::filesystem::create_directory(path+".bak");
    std::ofstream(path+".bak/keep")<<"backup";
    assert(replaceStagedRelease(path)==ReleaseReplace::RetryOnExit);
    assert(std::filesystem::exists(path) && std::filesystem::exists(stage));
    std::filesystem::remove_all(path+".bak");
    assert(replaceStagedRelease(path)==ReleaseReplace::Installed);
    assert(std::filesystem::exists(path+".bak") && !std::filesystem::exists(stage));
    std::filesystem::remove_all(dir);
    std::cout<<"Updater tests passed\n";
}
