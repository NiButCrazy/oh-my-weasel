#include "stdafx.h"
#include "WeaselTrayIcon.h"
#include <WeaselUtility.h>
#include <atlstr.h>

// nasty
#include <resource.h>

static const WCHAR* mode_label[] = {NULL, /*L"中文"*/ NULL, /*L"西文"*/ NULL,
                                    L"Under maintenance"};

WeaselTrayIcon::WeaselTrayIcon(weasel::UI& ui)
    : m_style(ui.style()),
      m_status(ui.status()),
      m_mode(INITIAL),
      m_disabled(false),
      m_dark_mode(false),
      m_system_dark_mode(IsUserDarkMode()) {}

void WeaselTrayIcon::CustomizeMenu(HMENU hMenu) {}

BOOL WeaselTrayIcon::Create(HWND hTargetWnd) {
  HMODULE hModule = GetModuleHandle(NULL);
  CIcon icon;
  icon.LoadIconW(m_system_dark_mode ? IDI_ZH_DARK : IDI_ZH);
  BOOL bRet =
      CSystemTray::Create(hModule, NULL, WM_WEASEL_TRAY_NOTIFY,
                          get_weasel_ime_name().c_str(), icon, IDR_MENU_POPUP);
  if (hTargetWnd) {
    SetTargetWnd(hTargetWnd);
  }
  if (!m_style.display_tray_icon) {
    RemoveIcon();
  } else {
    AddIcon();
  }
  return bRet;
}

void WeaselTrayIcon::RequestRefresh() {
  std::lock_guard<std::mutex> lock(m_state_mutex);
  if (!m_refresh_enabled) {
    return;
  }
  WeaselTrayIconState state = WeaselTrayIconState::From(m_style, m_status);
  // 托盘深浅色只跟随系统主题：m_ui->style() 会被活动会话的旧样式覆盖
  // （桌面、开始菜单等 .default 会话），导致深色切换后托盘不刷新。
  state.dark_mode = m_system_dark_mode.load(std::memory_order_relaxed);
  // 与已应用状态一致时无需刷新。
  if (state == m_applied_state) {
    // 已排队的请求可能携带中间状态，改为当前真实状态，避免应用过期快照。
    if (m_refresh_pending)
      m_pending_state = state;
    return;
  }
  // 已排队且状态相同则合并。
  if (m_refresh_pending && state == m_pending_state)
    return;
  m_pending_state = state;
  if (m_refresh_pending)
    return;
  m_refresh_pending = true;
  if (!::PostMessage(GetTargetWnd(), WM_WEASEL_SERVICE_NOTIFY, 0, 0)) {
    m_refresh_pending = false;
  }
}

void WeaselTrayIcon::SetSystemDarkMode(bool dark_mode) {
  m_system_dark_mode.store(dark_mode, std::memory_order_relaxed);
}

void WeaselTrayIcon::ApplyRefresh() {
  WeaselTrayIconState state;
  {
    std::lock_guard<std::mutex> lock(m_state_mutex);
    if (!m_refresh_pending || !m_refresh_enabled) {
      return;
    }
    state = m_pending_state;
    m_refresh_pending = false;
    m_refresh_in_progress = true;
  }
  Refresh(state);
  {
    std::lock_guard<std::mutex> lock(m_state_mutex);
    m_applied_state = state;
    m_refresh_in_progress = false;
  }
  m_state_cv.notify_all();
}

void WeaselTrayIcon::DisableRefresh() {
  std::unique_lock<std::mutex> lock(m_state_mutex);
  m_refresh_enabled = false;
  m_refresh_pending = false;
  m_state_cv.wait(lock, [this] { return !m_refresh_in_progress; });
}

void WeaselTrayIcon::Refresh(const WeaselTrayIconState& state) {
  if (!state.display_tray_icon &&
      !state.disabled)  // display notification when deploying
  {
    if (m_mode != INITIAL) {
      RemoveIcon();
      m_mode = INITIAL;
    }
    m_disabled = false;
    return;
  }
  WeaselTrayMode mode = state.disabled     ? DISABLED
                        : state.ascii_mode ? ASCII
                                           : ZHUNG;
  // 图标完全由 Weasel 控制：按中英与深浅状态选择内置图标。
  if (mode != m_mode || state.dark_mode != m_dark_mode) {
    ShowIcon();
    m_mode = mode;
    m_dark_mode = state.dark_mode;
    if (mode == ASCII)
      SetIcon(state.dark_mode ? IDI_EN_DARK : IDI_EN);
    else if (mode == ZHUNG)
      SetIcon(state.dark_mode ? IDI_ZH_DARK : IDI_ZH);
    else
      SetIcon(IDI_RELOAD);

    if (mode_label[mode] && m_disabled == false) {
      CString info;
      info.LoadStringW(IDS_STR_UNDER_MAINTENANCE);
      ShowBalloon(info, get_weasel_ime_name().c_str());
      m_disabled = true;
    }
    if (m_mode != DISABLED)
      m_disabled = false;
  } else if (!Visible()) {
    ShowIcon();
  }
}
