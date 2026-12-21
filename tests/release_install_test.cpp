#include "../src/ui/release_install.h"
#include <cassert>
#include <filesystem>
#include <iostream>
#include <unistd.h>
using namespace lunar::ui;
int main() {
    assert(stableReleaseTag("v0.8.7") && !stableReleaseTag("v1.0.0-beta") && !stableReleaseTag("v0.9.1/.."));
    assert(nroDigest("abc")=="ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
    std::string nro(65537,'x');
    nro.replace(16,4,"NRO0");
    auto sums=nroDigest(nro)+"  LunarNX.nro\n";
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
    std::filesystem::remove_all(dir);
    std::cout<<"Updater tests passed\n";
}
