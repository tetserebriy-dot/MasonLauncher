// SPDX-License-Identifier: GPL-3.0-only
#include "WindowFrame.h"

#include <QApplication>
#include <QDialog>
#include <QFileDialog>
#include <QHBoxLayout>
#include <QLabel>
#include <QMainWindow>
#include <QMouseEvent>
#include <QPainter>
#include <QToolButton>
#include <QWindow>
#include <QWizard>

#include "Application.h"
#include "ui/themes/ThemeManager.h"

#ifdef Q_OS_WIN
#include <windows.h>
#include <windowsx.h>

#include <dwmapi.h>
#include <shellapi.h>
#endif

namespace {
/// Width of the zone at the edges that resizes the window
constexpr int c_resizeZone = 6;

int borderWidth(const QWidget* window)
{
    return window->isMaximized() ? 0 : APPLICATION->themeManager()->skin().windowBorder();
}
}  // namespace

TitleBar::TitleBar(QWidget* window)
    : QFrame(window)
    , m_window(window)
    , m_icon(new QLabel(this))
    , m_title(new QLabel(this))
    , m_minimize(new QToolButton(this))
    , m_maximize(new QToolButton(this))
    , m_close(new QToolButton(this))
{
    setObjectName("titleBar");
    m_icon->setFixedSize(16, 16);
    m_title->setObjectName("windowTitle");
    m_title->setTextFormat(Qt::PlainText);
    m_title->setForegroundRole(QPalette::ButtonText);
    // a long title must not widen the window
    m_title->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);

    m_minimize->setObjectName("titleMinimize");
    m_maximize->setObjectName("titleMaximize");
    m_close->setObjectName("titleClose");
    connect(m_minimize, &QToolButton::clicked, window, &QWidget::showMinimized);
    connect(m_maximize, &QToolButton::clicked, this, &TitleBar::toggleMaximized);
    connect(m_close, &QToolButton::clicked, window, &QWidget::close);

    auto* layout = new QHBoxLayout(this);
    layout->setContentsMargins(10, 0, 5, 0);
    layout->setSpacing(4);
    layout->addWidget(m_icon);
    layout->addSpacing(4);
    layout->addWidget(m_title, 1);
    for (auto* button : { m_minimize, m_maximize, m_close }) {
        button->setProperty("role", "title");
        button->setFixedSize(30, 24);
        button->setIconSize({ 10, 10 });
        button->setFocusPolicy(Qt::NoFocus);
        layout->addWidget(button);
    }
    const bool isMain = qobject_cast<QMainWindow*>(window) != nullptr;
    m_minimize->setVisible(isMain);
    m_maximize->setVisible(isMain);
    refresh();
}

void TitleBar::refresh()
{
    const QIcon icon = m_window->windowIcon().isNull() ? QApplication::windowIcon() : m_window->windowIcon();
    const QPixmap picture = icon.pixmap(QSize(16, 16), devicePixelRatio());
    m_icon->setPixmap(picture);
    m_icon->setVisible(!picture.isNull());
    m_title->setText(m_window->windowTitle());
    m_minimize->setIcon(QIcon("theme:window-minimize.svg"));
    m_maximize->setIcon(QIcon(m_window->isMaximized() ? "theme:window-restore.svg" : "theme:window-maximize.svg"));
    m_close->setIcon(QIcon("theme:window-close.svg"));
}

bool TitleBar::canDragAt(const QPoint& position) const
{
    return rect().contains(position) && qobject_cast<QToolButton*>(childAt(position)) == nullptr;
}

void TitleBar::mousePressEvent(QMouseEvent* event)
{
    if (event->button() == Qt::LeftButton && m_window->windowHandle()) {
        m_window->windowHandle()->startSystemMove();
    }
}

void TitleBar::mouseDoubleClickEvent(QMouseEvent* event)
{
    if (event->button() == Qt::LeftButton && !m_maximize->isHidden()) {
        toggleMaximized();
    }
}

void TitleBar::changeEvent(QEvent* event)
{
    QFrame::changeEvent(event);
    if (event->type() == QEvent::StyleChange) {
        refresh();
    }
}

void TitleBar::toggleMaximized()
{
    if (m_window->isMaximized()) {
        m_window->showNormal();
    } else {
        m_window->showMaximized();
    }
}

WindowFrame::WindowFrame(QWidget* window) : QObject(window), m_window(window)
{
    const auto flags = window->windowFlags() | Qt::FramelessWindowHint;
    if (window->internalWinId()) {
        window->setWindowFlags(flags);
    } else {
        // setWindowFlags would hide the window that is being shown right now
        window->overrideWindowFlags(flags);
    }
    m_titleBar = new TitleBar(window);
    window->installEventFilter(this);
    updateLayout();
    m_titleBar->show();
    if (window->internalWinId()) {
        setUpNativeWindow();
    }
}

WindowFrame::~WindowFrame()
{
    WindowFrames::s_frames.removeIf([this](const auto& item) { return item.value() == this; });
}

bool WindowFrame::isResizable() const
{
    return m_window->minimumSize() != m_window->maximumSize() && !m_window->isMaximized() &&
           !(m_window->layout() && m_window->layout()->sizeConstraint() == QLayout::SetFixedSize);
}

bool WindowFrame::eventFilter(QObject* watched, QEvent* event)
{
    if (watched == m_window) {
        switch (event->type()) {
            case QEvent::Resize:
            case QEvent::StyleChange:
                updateLayout();
                break;
            case QEvent::WindowStateChange:
                updateLayout();
                m_titleBar->refresh();
                break;
            case QEvent::WindowTitleChange:
            case QEvent::WindowIconChange:
                m_titleBar->refresh();
                break;
            case QEvent::WinIdChange:
                setUpNativeWindow();
                break;
            case QEvent::Paint:
                paintBorder();
                break;
            default:
                break;
        }
    }
    return QObject::eventFilter(watched, event);
}

void WindowFrame::updateLayout()
{
    const int border = borderWidth(m_window);
    const QMargins margins(border, border + TitleBar::Height, border, border);
    if (m_window->contentsMargins() != margins) {
        m_window->setContentsMargins(margins);
    }
    m_titleBar->setGeometry(border, border, m_window->width() - border * 2, TitleBar::Height);
    m_titleBar->raise();
}

void WindowFrame::paintBorder()
{
    const int border = borderWidth(m_window);
    if (border == 0) {
        return;
    }
    const auto& skin = APPLICATION->themeManager()->skin();
    QPainter painter(m_window);
    const QRect all = m_window->rect();
    const int outline = qMax(1, border / 2);
    painter.setClipRegion(QRegion(all) - all.adjusted(border, border, -border, -border));
    painter.fillRect(all, skin.color("control"));
    painter.setClipRegion(QRegion(all) - all.adjusted(outline, outline, -outline, -outline));
    painter.fillRect(all, skin.color("controlDark"));
}

void WindowFrame::setUpNativeWindow()
{
#ifdef Q_OS_WIN
    const auto id = m_window->internalWinId();
    WindowFrames::s_frames.removeIf([this](const auto& item) { return item.value() == this; });
    if (!id) {
        return;
    }
    WindowFrames::s_frames.insert(id, this);

    // the window looks frameless only because WM_NCCALCSIZE gives the whole area to us.
    // With these styles the system still snaps, animates and shades it.
    const HWND window = reinterpret_cast<HWND>(id);
    LONG_PTR style = GetWindowLongPtrW(window, GWL_STYLE) | WS_CAPTION | WS_SYSMENU;
    if (isResizable()) {
        style |= WS_THICKFRAME;
    }
    if (qobject_cast<QMainWindow*>(m_window)) {
        style |= WS_THICKFRAME | WS_MINIMIZEBOX | WS_MAXIMIZEBOX;
    }
    SetWindowLongPtrW(window, GWL_STYLE, style);

    const MARGINS shadow{ 1, 1, 1, 1 };
    DwmExtendFrameIntoClientArea(window, &shadow);

    // both are known only to Windows 11, others ignore them
    constexpr DWORD cornerPreference = 33;
    constexpr DWORD borderColor = 34;
    const auto& skin = APPLICATION->themeManager()->skin();
    const DWORD corners = skin.windowBorder() > 0 ? 1 : 0;  // square for pixel themes
    DwmSetWindowAttribute(window, cornerPreference, &corners, sizeof(corners));
    const QColor outline = skin.color("controlDark");
    const COLORREF color = RGB(outline.red(), outline.green(), outline.blue());
    DwmSetWindowAttribute(window, borderColor, &color, sizeof(color));

    SetWindowPos(window, nullptr, 0, 0, 0, 0, SWP_FRAMECHANGED | SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
#endif
}

WindowFrames::WindowFrames(QObject* parent) : QObject(parent)
{
    qApp->installEventFilter(this);
    qApp->installNativeEventFilter(this);
}

WindowFrames::~WindowFrames()
{
    qApp->removeNativeEventFilter(this);
}

bool WindowFrames::eventFilter(QObject* watched, QEvent* event)
{
    // sent once, before the window is created and shown
    if (event->type() == QEvent::Polish && watched->isWidgetType()) {
        auto* widget = static_cast<QWidget*>(watched);
        const bool suitable = qobject_cast<QDialog*>(widget) || qobject_cast<QMainWindow*>(widget);
        // the system draws its own file dialogs, and a wizard has its own layout of the frame
        const bool excluded = qobject_cast<QFileDialog*>(widget) || qobject_cast<QWizard*>(widget);
        if (widget->isWindow() && suitable && !excluded) {
            new WindowFrame(widget);
        }
    }
    return QObject::eventFilter(watched, event);
}

bool WindowFrames::nativeEventFilter(const QByteArray& /*type*/, void* message, qintptr* result)
{
#ifdef Q_OS_WIN
    const auto* msg = static_cast<const MSG*>(message);
    if (msg->message != WM_NCCALCSIZE && msg->message != WM_NCHITTEST && msg->message != WM_NCACTIVATE) {
        return false;
    }
    const auto* frame = s_frames.value(reinterpret_cast<quintptr>(msg->hwnd));
    if (!frame) {
        return false;
    }

    if (msg->message == WM_NCACTIVATE) {
        // -1 asks not to draw the system title
        *result = DefWindowProcW(msg->hwnd, WM_NCACTIVATE, msg->wParam, -1);
        return true;
    }

    if (msg->message == WM_NCCALCSIZE) {
        if (msg->wParam == FALSE) {
            return false;
        }
        if (IsZoomed(msg->hwnd)) {
            // a maximized window is bigger than the screen by the invisible frame
            auto& area = reinterpret_cast<NCCALCSIZE_PARAMS*>(msg->lParam)->rgrc[0];
            MONITORINFO monitor{};
            monitor.cbSize = sizeof(monitor);
            if (GetMonitorInfoW(MonitorFromRect(&area, MONITOR_DEFAULTTONEAREST), &monitor)) {
                RECT visible;
                if (IntersectRect(&visible, &area, &monitor.rcWork)) {
                    area = visible;
                }
                APPBARDATA taskbar{};
                taskbar.cbSize = sizeof(taskbar);
                if (SHAppBarMessage(ABM_GETSTATE, &taskbar) & ABS_AUTOHIDE) {
                    area.bottom -= 1;  // a hidden taskbar has to feel the mouse
                }
            }
        }
        *result = 0;
        return true;
    }

    POINT point{ GET_X_LPARAM(msg->lParam), GET_Y_LPARAM(msg->lParam) };
    ScreenToClient(msg->hwnd, &point);
    const auto* window = frame->window();
    const qreal ratio = window->devicePixelRatioF();
    const QPoint position(qFloor(point.x / ratio), qFloor(point.y / ratio));

    if (frame->isResizable()) {
        const bool left = position.x() < c_resizeZone;
        const bool right = position.x() >= window->width() - c_resizeZone;
        const bool top = position.y() < c_resizeZone;
        const bool bottom = position.y() >= window->height() - c_resizeZone;
        if (left || right || top || bottom) {
            if (top) {
                *result = left ? HTTOPLEFT : right ? HTTOPRIGHT : HTTOP;
            } else if (bottom) {
                *result = left ? HTBOTTOMLEFT : right ? HTBOTTOMRIGHT : HTBOTTOM;
            } else {
                *result = left ? HTLEFT : HTRIGHT;
            }
            return true;
        }
    }
    const auto* bar = frame->titleBar();
    *result = bar->canDragAt(bar->mapFrom(window, position)) ? HTCAPTION : HTCLIENT;
    return true;
#else
    Q_UNUSED(message)
    Q_UNUSED(result)
    return false;
#endif
}
