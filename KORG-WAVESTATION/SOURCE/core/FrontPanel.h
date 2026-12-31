// The instrument's front panel as a state machine: buttons and dial in, a 240 x 64 dot LCD out. No graphics toolkit involved.
// Page names, soft keys and fields follow Korg's guides. The exact dot layout of each page is this project's own.
#pragma once
#include "Control.h"
namespace ws {
enum class Key : uint8_t { Soft1, Soft2, Soft3, Soft4, Soft5, Soft6, Up, Down, Left, Right, Inc, Dec, Exit, Compare, Jump, Enter, Minus, D0, D1, D2, D3, D4, D5, D6, D7, D8, D9 };
enum class Page : uint8_t { Select, EditPerf, PartDetail, Zones, Name, Effects, FxEdit, WritePerf, EditPatch, Modules, Waves, WaveSeq, SeqUtils, MixEnv, MixMod, WritePatch, Global, Scale, Foot, Analog, Midi, Multiset, Sysex, View, Copy };

class FrontPanel {
public:
    static constexpr int kW = 240, kH = 64, kCols = 40, kRows = 8;
    static constexpr double kEntryMs = 1200;                 // a lone first digit counts as complete after this pause
    explicit FrontPanel(Control&);
    // Connections that depend on the surrounding program; all optional.
    std::function<void(int bank, int num)> onSelect; std::function<void()> onGlobals; std::function<void(bool on)> onTestNote; std::function<void()> onImport, onExport; std::function<std::pair<float, float>()> joystick; int exportBank = 0;
    // Input
    void key(Key); void dial(int steps); void tick(double ms); void type(char); void click(int dotX, int dotY); void jumpMark(bool mark);
    void stepPerformance(int delta);                         // immediate; wraps, and continues into the next bank that holds data
    void selectPerformance(int bank, int num);
    // Output
    void refresh();                                          // redraws from the current data; true state is always read back from Control
    const std::array<uint8_t, size_t(kW * kH)>& dots() const { return px; } std::string row(int r) const; unsigned revision() const { return rev; }
    Page page() const { return pg; } bool compareLed() const { return c.comparing(); } bool nameEntry() const { return pg == Page::Name; } int layoutErrors() const { return errors; }
    std::string softLabel(int i) const { return soft[size_t(i)].label; } int numFields() const { return int(fields.size()); } int cursor() const { return cur; } std::string entry() const { return typed; } int part() const { return prt; }
    void open(Page); void openWrite(bool patch);
    static const char* pageName(Page);
private:
    struct Fld { int col, row, width; int value, lo, hi; std::function<void(int)> set; std::string text; std::function<bool(int)> ok; bool big; };
    struct Soft { std::string label; std::function<void()> act; bool lit = false; };
    void build(); void put(int col, int row, const std::string&, bool inv = false, bool big = false); void line(int x0, int y0, int x1, int y1); void dot(int x, int y) { if (x >= 0 && y >= 0 && x < kW && y < kH) px[size_t(y * kW + x)] = 1; }
    Fld& field(int col, int row, int width, int value, int lo, int hi, std::string text, std::function<void(int)> set, bool big = false);
    void key_(int i, std::string label, std::function<void()> act, bool lit = false); void title(const std::string&);
    void change(int delta); void commit(); void digit(int d); void move(int dx, int dy); void push(Page); void message(std::string); void globalsEdited();
    void bankField(int col, int row, int width, int value, std::function<void(int)>, bool big = false); void perfField(int i, int part, int col, int row, int labelW); void patchField(int f, int col, int row, int labelW, int valueW); void waveField(int f, int col, int row, int labelW, int valueW);
    void waveNumberField(int w, int col, int row); int waveHi() const; int waveMask() const;
    Control& c; std::array<uint8_t, size_t(kW * kH)> px{}; std::array<std::string, size_t(kRows)> text; std::array<std::array<bool, size_t(kCols)>, size_t(kRows)> used{}; std::vector<Fld> fields; std::array<Soft, 6> soft;
    Page pg = Page::Select; int cur = 0; std::array<int, 32> savedCur{}; std::vector<Page> back; std::string typed, msg; double typedAge = 0, msgLeft = 0; bool neg = false; unsigned rev = 0; int errors = 0;
    int prt = 0, wv = 0, module = 0, slot = 0, seqBank = 0, seqNum = 0, step = 0, stepTop = 0, point = 0, namePos = 0, destBank = 0, destNum = 0, scaleNum = 0, viewBank = 0, viewTop = 0, chan = 0, sxBank = 0, fxTop = 0, copySrc = 0, mutes = 0, sentPart = -1, sentStep = -1; bool nameIsPatch = false, testOn = false, partSolo = false, stepSolo = false, waveInc = false; std::vector<Page> marks; size_t markAt = 0;
};
extern const uint8_t kFont5x7[95][5];
}
