// Application state shared by the panes.
#pragma once
#include "player.h"
#include "ui.h"
#include <map>

#define APP_NAME "FeatherCut"
#define APP_VERSION "1.1"

// The dialog that is open. Export: settings, running, finished. Task = background work with a progress bar.
enum { MD_NONE, MD_EXPORT, MD_EXPORTING, MD_EXPORTED, MD_CAPTIONS, MD_TASK, MD_LOGIN, MD_CLOUD };
struct ExportState {
    int stage = MD_NONE;
    int res = 1080, fps = 30, quality = 1, speed = 0;
    bool audioOnly = false;
    std::string path, result;
    std::thread th;
    std::atomic<double> progress{0};
    std::atomic<bool> cancel{false}, done{false};
    double began = 0;
    std::mutex mu;
};

struct App {
    Ui ui;
    Project p;
    Player player;
    Worker worker;
    HWND hwnd = nullptr, hText = nullptr, hNum = nullptr, hCloud[3] = {};
    // editing
    std::vector<int> sel;
    std::vector<std::shared_ptr<Project>> undo, redo;
    std::shared_ptr<Project> pre;       // state before the edit in progress
    std::vector<std::pair<bool, Clip>> clipboard;
    std::string file;
    bool modified = false, autosaveDue = false, ownsAutosave = true;
    double head = 0;                    // playhead shown on screen
    // view
    int tab = 0, inspTab = 0, leftScroll = 0, inspScroll = 0, quality = 0;
    double pps = 60, scrollX = 0;
    int scrollY = 0;
    bool snap = true, proxies = true;
    Rc rTop, rLeft, rView, rInsp, rTime;
    unsigned dirty = 0;                 // panes to redraw
    int binDrag = 0, binSel = 0;        // media id being dragged from the bin / selected in it
    bool binMoving = false;
    std::string toast; double toastEnd = 0;
    ExportState ex;
    std::vector<std::string> fonts;

    void beginEdit() { pre = std::make_shared<Project>(p); }
    void changed(bool tidy = true);
    void publish();
    void doUndo(bool redoing);
    Clip *cur();                        // first selected clip
    bool selected(int id) const { for (int s : sel) if (s == id) return true; return false; }
    void select(int id, bool add = false);
    void seek(double t, bool scrub = false);
    void togglePlay();
    void say(const std::string &s);

    void splitAt();
    void deleteSel();
    void duplicate();
    void copySel();
    void paste();
    void trimToHead(bool left);
    void addMedia(int mediaId, double t, int track);   // track -1 = automatic
    void addText(const Clip &style);
    void importFiles(const std::vector<std::string> &files, bool toTimeline = false, double t = 0);
    void importDialog();
    MediaP importOne(const std::string &file);         // null when it cannot be opened
    void importSrt(const std::string &path);
    void locateMedia(int id);
    void removeMedia(int id);
    void setCanvas(int w, int h);
    void snapshot();

    bool confirmDiscard();
    void newProject();
    void open(const std::string &path);
    void openDialog();
    bool save(bool as);
    void loaded();
    void runTask(const std::string &title, std::function<std::string(const std::function<bool(double)> &)> work, std::function<void(std::string)> done);
    void taskMessage();
    void stopTask();
    bool recording() const;
    void startRecording();
    void pumpRecording();
    void stopRecording();
    void openCaptions();
    void savePackage();
    void openPackage(const std::string &path);
    void openCloud();
    void startExport();
    void endExport();
};
extern App a;

enum { P_TOP = 1, P_LEFT = 2, P_VIEW = 4, P_INSP = 8, P_TIME = 16, P_MODAL = 32, P_ALL = 31 };
void paneTop();
void paneLeft();
void paneView();
void paneInsp();
void paneTime();
void paneModal();
void modalExtra();                      // dialogs from extras.cpp
int paneSound(Rc g, int y);             // Sound tab; returns the y below it
void soundTick();
void cloudConnect();
void placeCloudFields();
void restoreStock(Media &m);
Clip textStyle(int i);
void drawHead();                        // the playhead line, over the cached timeline
bool timeDropPos(int mx, int my, double &t, int &track);
void askNumber(Rc r, const std::string &val, std::function<void(double)> f);
std::string fmtTime(double t, bool frames = true);
std::vector<std::string> openDialogFiles(const wchar_t *filter, bool multi, const wchar_t *title);
std::string saveDialogFile(const wchar_t *filter, const wchar_t *ext, const std::string &name);
void drawImage(Rc r, const Image &im);
void timelineWheel(int delta, bool ctrl, bool shift);
void zoomTimeline(double f, int anchorX);
void fitTimeline();
bool timelineBusy();
