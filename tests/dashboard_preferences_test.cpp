#include "../src/ui/dashboard_preferences.h"
#include "../src/ui/local_wallpaper.h"
#include <cassert>
#include <iostream>
using namespace lunar::ui;
int main(){
    DashboardPreferences state; state.motion=false;state.dim=40;
    for(int i=0;i<7;++i)assert(toggleDashboardKey(state.pins,"p:GAME"+std::to_string(i),state.max_pins));
    assert(!toggleDashboardKey(state.pins,"p:OVERFLOW",state.max_pins));
    assert(toggleDashboardKey(state.pins,"p:GAME0",state.max_pins));
    assert(!toggleDashboardKey(state.pins,"p:bad\nkey",state.max_pins));
    for(int i=0;i<40;++i)recordDashboardRecent(state,"t:TITLE"+std::to_string(i));
    recordDashboardRecent(state,"t:TITLE37");assert(state.recent.front()=="t:TITLE37"&&state.recent.size()==25);
    state.groups[0].name="Campaigns to finish";assert(toggleDashboardKey(state.groups[0].titles,"p:GAME3",state.max_group));
    const auto legacy=encodeDashboardPreferences(state,"Nova");
    assert(decodeDashboardPreferences(legacy.substr(0,legacy.find("profile86")),"Nova").pins==state.pins);
    assert(promoteDashboardPin(state,"p:GAME4"));
    assert(state.pins.front()=="p:GAME4" && state.pins.size()==6);
    assert(!promoteDashboardPin(state,"p:GAME4") && !promoteDashboardPin(state,"p:NOT_PINNED"));
    state.pins_only=true;
    state.banner=4;state.auto_update=true;state.private_profile=true;state.motto="My games";state.featured_achievement="100 G    First flight";
    auto data=encodeDashboardPreferences(state,"Nova");auto copy=decodeDashboardPreferences(data,"Nova");
    assert(copy.banner==4 && copy.auto_update && copy.private_profile && copy.motto==state.motto);
    assert(copy.featured_achievement == state.featured_achievement);
    assert(copy.pins_only);
    assert(!decodeDashboardPreferences(data.substr(0,data.find("home100")),"Nova").pins_only);
    assert(!decodeDashboardPreferences(data.substr(0,data.find("home100"))+"home100 9\n","Nova").pins_only);
    assert(dashboardVersionNewer("v1.0.0","0.9.9"));
    assert(decodeDashboardPreferences(data.substr(0,data.find("showcase89")),"Nova").featured_achievement.empty());
    assert(!validFeaturedAchievement("bad\nname") && !validFeaturedAchievement(std::string(193,'x')));
    assert(copy.pins==state.pins&&copy.recent==state.recent&&copy.groups[0].name==state.groups[0].name&&copy.groups[0].titles==state.groups[0].titles&&!copy.motion&&copy.dim==40);
    assert(decodeDashboardPreferences(data,"Other").pins.empty());assert(decodeDashboardPreferences("LNX85 \"Nova\" 1 0 999999999","Nova").pins.empty());
    assert(decodeDashboardPreferences(std::string(16385,'a'),"Nova").recent.empty());
    assert(dashboardPreferencesPath("Nova")!=dashboardPreferencesPath("Other"));
    assert(!validGroupName("\n")&&validGroupName("Game night"));
    assert(dashboardVersionNewer("v0.9.0","0.8.5"));assert(!dashboardVersionNewer("v0.8.1","0.8.5"));assert(!dashboardVersionNewer("v0.9.0-rc1","0.8.5"));
    std::string png("\x89PNG\r\n\x1a\n\0\0\0\x0dIHDR\0\0\x05\0\0\0\x02\xd0",24);
    assert(dashboardWallpaperDimensions(png));png[16]=1;assert(!dashboardWallpaperDimensions(png));
    const unsigned char jpeg[]={255,216,255,192,0,8,8,2,208,5,0,1};
    assert(dashboardWallpaperDimensions(std::string(reinterpret_cast<const char*>(jpeg),sizeof jpeg)));
    assert(!dashboardWallpaperDimensions("RIFF1234WEBP"));assert(!dashboardWallpaperDimensions("\xff\xd8\xff"));
    std::cout<<"dashboard preference and wallpaper tests passed\n";
}
