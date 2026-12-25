#pragma once
#ifdef __SWITCH__
#include <borealis.hpp>
#include "../app/stream_controller.h"
#include "poster_loader.h"
#include "cloud_library_model.h"
#include "home_channels.h"
#include "dashboard_preferences.h"
#include "release_update_state.h"
#include <memory>
#include <atomic>
#include <string>
#include <vector>

namespace lunar::ui {

brls::Activity* makeInGameAccountGuide(std::shared_ptr<app::StreamController> controller);

class MainActivity : public brls::Activity {
public:
    MainActivity(std::shared_ptr<app::StreamController> ctrl);
    ~MainActivity();
    brls::View* createContentView() override;
    void onResume() override;

private:
    std::vector<brls::Image*> covers_;
    brls::Box* library_ = nullptr;
    brls::Box* home_ = nullptr;
    brls::Box* shelf_ = nullptr;
    brls::Button* home_button_ = nullptr;
    brls::Label* home_status_ = nullptr;
    DashboardPreferences dashboard_prefs_;
    bool persistDashboard(const DashboardPreferences& next);
    void openGroups();
    void openGroup(size_t index);
    void editGameGroups(const api::CloudTitle& title);
    void togglePin(const api::CloudTitle& title);
    void openHomePreferences();
    void checkForUpdate(bool automatic = false);
    void showUpdateScreen();
    void openUpdateSettings();
    void openCloudPlaytime();
    void openLibraryStatus();
    void openOwnedSettings();
    bool setMarkedOwned(const std::string& key, bool owned);
    std::string ownership_user_;
    std::set<std::string> marked_owned_;
    brls::Image* library_avatar_ = nullptr;
    void openOpenXbl();
    void runOpenXblSync(std::string key,bool remove);
    bool open_sync_=false;
    void promotePin(const api::CloudTitle& title);
    void onPause() override { dashboard_active_ = false; }
    bool dashboard_active_ = false;
    std::shared_ptr<ReleaseUpdateState> update_state_;
    bool update_installed_ = false;
    bool update_check_running_ = false;
    void openGuide();
    void openProfile();
    void openAppearance();
    void bindWallpaper(brls::View* tile, const api::CloudTitle& title);
    void applyWallpaper(PosterLoader::BatchId batch);
    brls::Box* wallpaper_ = nullptr;
    brls::Box* game_notice_=nullptr;
    void gameNotice(const api::CloudTitle& game,const char* key);
    void browse(CloudLibraryFilter filter, bool search = false);
    void showHome();
    void refreshShelf();
    void renderShelf(bool restore);
    void changeChannel(HomeChannel channel, api::CloudTitle source = {});
    void chooseChannel();
    void pageShelf(int direction);
    void quickPlay(const api::CloudTitle& title);
    HomeChannel channel_ = HomeChannel::Home;
    api::CloudTitle related_source_;
    std::vector<api::CloudTitle> channel_games_;
    size_t home_page_ = 0, home_slot_ = 0;
    unsigned shuffle_seed_ = 0;
    brls::Label* channel_label_ = nullptr;
    brls::Label* shortcut_label_ = nullptr;
    std::shared_ptr<app::StreamController> ctrl_;
    std::shared_ptr<std::atomic<bool>> alive_ = std::make_shared<std::atomic<bool>>(true);
    std::shared_ptr<std::atomic<bool>> connecting_ = std::make_shared<std::atomic<bool>>(false);
    std::shared_ptr<std::atomic<bool>> fetching_cloud_ = std::make_shared<std::atomic<bool>>(false);
    brls::Label* gamer_tag_ = nullptr;
    brls::Label* home_score_ = nullptr;
    brls::Label* home_tier_ = nullptr;
    brls::Label* library_count_ = nullptr;
    brls::Image* avatar_ = nullptr;
    std::shared_ptr<const std::string> gamerpic_;
    api::DashboardAccount profile_;
    bool gamerpic_loading_ = false;
    void refreshGamerpic();
    brls::ScrollingFrame* scroll_frame_ = nullptr;
    brls::Box* console_list_ = nullptr; // current library page
    brls::Label* status_ = nullptr;
    brls::Button* refresh_btn_ = nullptr;
    brls::Button* cloud_search_btn_ = nullptr;
    brls::Box* cloud_toolbar_ = nullptr;
    brls::Button *library_games_ = nullptr, *library_full_ = nullptr;
    brls::Button* cloud_all_tab_ = nullptr;
    brls::Button* cloud_recent_tab_ = nullptr;
    brls::Button* cloud_new_tab_ = nullptr;
    brls::Button* favorites_tab_ = nullptr;
    std::set<std::string> favorites_;
    std::set<std::string> play_later_;
    std::vector<api::CloudTitle> session_recents_;
    bool recent_dirty_ = false;
    brls::Button* play_later_tab_ = nullptr;
    brls::Button* catalog_tab_ = nullptr;
    brls::Button* selectedCloudTab() const;
    std::vector<api::CloudTitle> effectiveRecentTitles() const;
    void togglePlayLater(const api::CloudTitle& title);
    void openGameDetails(const api::CloudTitle& title);
    void openCatalog();
    void toggleFavorite(const api::CloudTitle& title);
    brls::Button* apps_tab_ = nullptr;
    brls::Button* density_tab_ = nullptr;
    bool large_covers_ = false;
    bool apps_mode_ = false;
    void showAppsLibrary();
    std::shared_ptr<bool> guide_visible_;
    bool marked_only_=false;
    brls::Box* library_tools_=nullptr;
    brls::Button* ownership_filter_=nullptr;
    brls::Button* cloud_sort_btn_ = nullptr;
    brls::Button* cloud_more_btn_ = nullptr;
    brls::Button* cloud_prev_sentinel_ = nullptr;
    brls::Label* content_title_ = nullptr;
    brls::Label* content_subtitle_ = nullptr;
    std::string cloud_search_query_;
    CloudLibraryFilter cloud_filter_ = CloudLibraryFilter::Recent;
    CloudLibrarySort cloud_sort_ = CloudLibrarySort::RecentFirst;
    size_t cloud_visible_limit_ = 20;
    size_t cloud_page_start_ = 0;
    size_t cloud_rendered_count_ = 0;
    PosterLoader::BatchId cloud_poster_batch_ = 0;
    std::shared_ptr<std::atomic<bool>> page_request_;
    std::vector<std::vector<brls::View*>> cloud_navigation_rows_;

    int stream_width_ = 1280;
    int stream_height_ = 720;
    int stream_bitrate_kbps_ = 10000;
    std::string preferred_game_language_ = "auto";
    stream::VideoBackend video_backend_ = stream::VideoBackend::HardwareZeroCopy;
    stream::PostProcessMode post_process_mode_ = stream::PostProcessMode::Off;
    bool dithering_enabled_ = false;
    bool vibration_enabled_ = true;
    int rumble_strength_percent_ = 50;
    std::atomic<bool> signout_running_{false};

    void startCloudTitleStream(const api::CloudTitle& game);
    void installStateCallback();
    void refreshCloudTitles();
    void rebuildCloudList();
    void prepareConsoleListForReplacement(brls::View* preferred_focus = nullptr);
    void setConsoleListMessage(const std::string& message);
    void setListLoading(const std::string& title, const std::string& detail);
    void setFetchControlsEnabled(bool enabled);
    void updateRefreshButtonLabel();
    void promptCloudSearch();
    void updateCloudSearchButtonLabel();
    void selectCloudTab(CloudLibraryFilter filter, bool focus_tab = true);
    void stepCloudTab(int direction);
    void cycleCloudSort();
    void loadMoreCloudTitles();
    void loadPreviousCloudTitles();
    void updateCloudToolbar();
    brls::View* appendCloudCards(const std::vector<api::CloudTitle>& items,
                                 size_t start_index);
    void attachCloudMoreButton(size_t remaining);
    void attachCloudPreviousSentinel();
    void rewireCloudNavigation();
    void confirmSignOut();
    void resetToAuthActivity();
    void refreshCurrentSource();
    void openDashboardSettings();
    void openImmersion();
    void openPower();
    brls::Box* highlight_art_ = nullptr;
    std::shared_ptr<std::string> home_focus_title_ = std::make_shared<std::string>();
    std::shared_ptr<size_t> home_focus_slot_ = std::make_shared<size_t>(0);
    void openStreamSettings();
};

} // namespace lunar::ui
#endif
