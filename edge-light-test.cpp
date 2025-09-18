// Moazam Mustafa
// purpose of this project is to be able to change the LED colors of your dualsense controller
// be sure to have third part such as steam or dsx be turned off entirely, it could get in the way of this program working

#include <windows.h>
#include <hidapi/hidapi.h>
#include <cstdint>
#include <vector>
#include <string>
#include <sstream>

// Flag bits from Sony's hid-playstation driver
// valid_flag1
static constexpr uint8_t F1_MIC_MUTE_LED_ENABLE = 0x01; // BIT(0)
static constexpr uint8_t F1_POWER_SAVE_ENABLE = 0x02; // BIT(1)
static constexpr uint8_t F1_LIGHTBAR_CONTROL_ENABLE = 0x04; // BIT(2)  <-- IMPORTANT
static constexpr uint8_t F1_RELEASE_LEDS = 0x08; // BIT(3)
static constexpr uint8_t F1_PLAYER_INDICATOR_ENABLE = 0x10; // BIT(4)

// valid_flag2
static constexpr uint8_t F2_LIGHTBAR_SETUP_ENABLE = 0x02; // BIT(1)  <-- IMPORTANT

// lightbar_setup field
static constexpr uint8_t LIGHTBAR_SETUP_LIGHT_OUT = 0x02; // BIT(1)

// DualSense USB report (must be 64 bytes total)
#pragma pack(push, 1)
struct DSOutputCommon {
    uint8_t  valid_flag0{};
    uint8_t  valid_flag1{};
    uint8_t  motor_r{};
    uint8_t  motor_l{};
    uint8_t  audio[4]{};
    uint8_t  mute_led{};
    uint8_t  power_save{};
    uint8_t  reserved2[28]{};
    uint8_t  valid_flag2{};
    uint8_t  reserved3[2]{};
    uint8_t  lightbar_setup{};
    uint8_t  led_brightness{};   // 0=bright, 1=mid, 2=dim
    uint8_t  player_leds{};      // 5 white dots bitmap
    uint8_t  r{}, g{}, b{};      // lightbar
};
struct DSUSBReport {
    uint8_t report_id{ 0x02 };
    DSOutputCommon common{};
    uint8_t pad[16]{};
};
#pragma pack(pop)
static_assert(sizeof(DSUSBReport) == 64, "USB report must be 64 bytes.");

// Globals
static constexpr unsigned short VID = 0x054C; // Sony
static constexpr unsigned short PID = 0x0DF2; // DualSense Edge (USB)

static std::vector<std::string> g_paths; // all HID interface paths we’ll try

static void msg_info(const std::wstring& s) {
    MessageBoxW(nullptr, s.c_str(), L"DualSense Edge LEDs", MB_OK);
}
static void msg_err(const std::wstring& s) {
    MessageBoxW(nullptr, s.c_str(), L"DualSense Edge LEDs", MB_ICONERROR | MB_OK);
}

// Enumerate ALL interfaces (Edge exposes several)
static void enumerate_all_interfaces() {
    g_paths.clear();
    hid_device_info* list = hid_enumerate(VID, PID);
    for (hid_device_info* it = list; it; it = it->next) {
        if (it->path) g_paths.emplace_back(it->path);
    }
}

// Send one 64-byte report to a specific interface
static bool send_report_to_path(const std::string& path, const DSUSBReport& rep) {
    hid_device* dev = hid_open_path(path.c_str());
    if (!dev) return false;
    int sent = hid_write(dev, reinterpret_cast<const unsigned char*>(&rep), sizeof(rep));
    hid_close(dev);
    return sent == sizeof(rep);
}

// Build a strong setup packet
static void build_setup(DSUSBReport& rep) {
    rep = DSUSBReport{};
    rep.common.valid_flag2 = F2_LIGHTBAR_SETUP_ENABLE;   // enable setup block
    rep.common.lightbar_setup = LIGHTBAR_SETUP_LIGHT_OUT;   // reset/fade
    rep.common.led_brightness = 0x00;                       // bright
    rep.common.player_leds = 0x1F;                       // all 5 dots ON (visual proof)
    rep.common.valid_flag1 = uint8_t(F1_LIGHTBAR_CONTROL_ENABLE | F1_PLAYER_INDICATOR_ENABLE);
}

// Build a color packet
static void build_color(DSUSBReport& rep, uint8_t r, uint8_t g, uint8_t b, uint8_t brightness = 0x00) {
    rep = DSUSBReport{};
    rep.common.valid_flag1 = uint8_t(F1_LIGHTBAR_CONTROL_ENABLE | F1_PLAYER_INDICATOR_ENABLE);
    rep.common.valid_flag2 = F2_LIGHTBAR_SETUP_ENABLE;   // keep setup-enable asserted (safer)
    rep.common.led_brightness = brightness;
    rep.common.player_leds = 0x1F;                       // keep dots on so you know it worked
    rep.common.r = r; rep.common.g = g; rep.common.b = b;
}

// Send setup twice + color once to EVERY interface; return how many interfaces accepted any write
static int send_to_all(uint8_t r, uint8_t g, uint8_t b, uint8_t brightness = 0x00) {
    DSUSBReport setup{}, color{};
    build_setup(setup);
    build_color(color, r, g, b, brightness);

    int successes = 0;
    for (const auto& path : g_paths) {
        bool ok = false;
        ok |= send_report_to_path(path, setup);
        ok |= send_report_to_path(path, setup);
        ok |= send_report_to_path(path, color);
        if (ok) successes++;
    }
    return successes;
}

// UI to select different colors
enum BtnId { BTN_RED = 100, BTN_GREEN, BTN_BLUE, BTN_YELLOW, BTN_PURPLE, BTN_CYAN, BTN_WHITE, BTN_OFF };

LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
    case WM_CREATE: {
        int x = 12, y = 12, w = 90, h = 36, gap = 8;
        auto mkbtn = [&](int id, const wchar_t* text) {
            CreateWindowW(L"BUTTON", text, WS_TABSTOP | WS_VISIBLE | WS_CHILD | BS_PUSHBUTTON,
                x, y, w, h, hwnd, (HMENU)id,
                (HINSTANCE)GetWindowLongPtr(hwnd, GWLP_HINSTANCE), nullptr);
            x += w + gap;
            };
        mkbtn(BTN_RED, L"Red");
        mkbtn(BTN_GREEN, L"Green");
        mkbtn(BTN_BLUE, L"Blue");
        mkbtn(BTN_YELLOW, L"Yellow");
        x = 12; y += h + gap;
        mkbtn(BTN_PURPLE, L"Purple");
        mkbtn(BTN_CYAN, L"Cyan");
        mkbtn(BTN_WHITE, L"White");
        mkbtn(BTN_OFF, L"Off");
        return 0;
    }
    case WM_COMMAND: {
        uint8_t r = 0, g = 0, b = 0;
        switch (LOWORD(wParam)) {
        case BTN_RED:    r = 0xFF; g = 0x00; b = 0x00; break;
        case BTN_GREEN:  r = 0x00; g = 0xFF; b = 0x00; break;
        case BTN_BLUE:   r = 0x00; g = 0x00; b = 0xFF; break;
        case BTN_YELLOW: r = 0xFF; g = 0xFF; b = 0x00; break;
        case BTN_PURPLE: r = 0x80; g = 0x00; b = 0x80; break;
        case BTN_CYAN:   r = 0x00; g = 0xFF; b = 0xFF; break;
        case BTN_WHITE:  r = 0xFF; g = 0xFF; b = 0xFF; break;
        case BTN_OFF:    r = 0x00; g = 0x00; b = 0x00; break;
        }
        int ok = send_to_all(r, g, b, 0x00);
        return 0;
    }
    case WM_DESTROY: PostQuitMessage(0); return 0;
    default: return DefWindowProc(hwnd, msg, wParam, lParam);
    }
}

// Entry point
int APIENTRY wWinMain(HINSTANCE hInst, HINSTANCE, LPWSTR, int nCmdShow) {
    if (hid_init() != 0) { msg_err(L"hid_init failed."); return 0; }
    enumerate_all_interfaces();

    const wchar_t* CLS = L"DS_Edge_LED_Buttons";
    WNDCLASSW wc{}; wc.lpfnWndProc = WndProc; wc.hInstance = hInst; wc.lpszClassName = CLS;
    wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
    wc.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1);
    RegisterClassW(&wc);

    HWND hwnd = CreateWindowW(CLS, L"DualSense Edge LEDs",
        WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX,
        CW_USEDEFAULT, CW_USEDEFAULT, 420, 140,
        nullptr, nullptr, hInst, nullptr);
    ShowWindow(hwnd, nCmdShow);
    UpdateWindow(hwnd);

    MSG msg{};
    while (GetMessage(&msg, nullptr, 0, 0)) { TranslateMessage(&msg); DispatchMessage(&msg); }

    hid_exit();
    return 0;
}
