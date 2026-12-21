#include "../src/app/installation_migration.h"
#include <cassert>
#include <filesystem>
#include <iostream>
#include <unistd.h>
namespace fs=std::filesystem;
using namespace lunar::app;
int main() {
    char temp[]="/tmp/xphere-migrate-XXXXXX";
    assert(mkdtemp(temp));
    const std::string root=temp, legacy=root+"/LunarNX", install=root+"/Xphere";
    assert(ensureDirectory(legacy));
    std::ofstream(legacy+"/token.json")<<"token fixture";
    std::ofstream(legacy+"/config.json")<<"config fixture";
    std::ofstream(legacy+"/dashboard85-123abcd.txt")<<"profile fixture";
    std::ofstream(legacy+"/unrelated.txt")<<"ignored";
    assert(migrateDataRoot(legacy,install)==install+"/data");
    assert(existsFile(install+"/data/token.json"));
    assert(existsFile(install+"/data/dashboard85-123abcd.txt"));
    assert(!existsFile(install+"/data/unrelated.txt"));
    assert(existsFile(legacy+"/token.json"));
    std::ofstream(install+"/data/token.json")<<"new fixture";
    assert(migrateDataRoot(legacy,install)==install+"/data");
    std::string value; std::ifstream(install+"/data/token.json")>>value;
    assert(value=="new");
    std::string nro(128,'\0'); nro.replace(16,4,"NRO0");
    std::ofstream(legacy+"/LunarNX.nro",std::ios::binary).write(nro.data(),nro.size());
    assert(copyMigrationFile(legacy+"/LunarNX.nro",install+"/Xphere.nro",1024,true));
    assert(!copyMigrationFile(legacy+"/LunarNX.nro",install+"/Xphere.nro",1024,true));
    assert(!copyMigrationFile(legacy+"/config.json",install+"/bad.nro",1024,true));
    assert(!existsFile(install+"/bad.nro"));
    const std::string fail=root+"/blocked";
    std::ofstream(fail)<<"not a directory";
    assert(migrateDataRoot(legacy,fail)==legacy);
    fs::remove_all(root);
    std::cout<<"installation migration tests passed\n";
}
