// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include <QAbstractNativeEventFilter>
#include <QFrame>
#include <QHash>
#include <QObject>

class QLabel;
class QToolButton;

/// Title and buttons of a window in the style of the theme
class TitleBar : public QFrame {
    Q_OBJECT

   public:
    static constexpr int Height = 34;

    explicit TitleBar(QWidget* window);

    /// Icon, title and state of the window have changed
    void refresh();
    /// False over the buttons
    bool canDragAt(const QPoint& position) const;

   protected:
    // Windows moves the window itself, see WindowFrames
    void mousePressEvent(QMouseEvent* event) override;
    void mouseDoubleClickEvent(QMouseEvent* event) override;
    void changeEvent(QEvent* event) override;

   private:
    void toggleMaximized();

    QWidget* m_window;
    QLabel* m_icon;
    QLabel* m_title;
    QToolButton* m_minimize;
    QToolButton* m_maximize;
    QToolButton* m_close;
};

/// Replaces the system frame of one window with TitleBar and a border of the theme
class WindowFrame : public QObject {
    Q_OBJECT

   public:
    explicit WindowFrame(QWidget* window);
    ~WindowFrame() override;

    QWidget* window() const { return m_window; }
    const TitleBar* titleBar() const { return m_titleBar; }
    bool isResizable() const;

   protected:
    bool eventFilter(QObject* watched, QEvent* event) override;

   private:
    void updateLayout();
    void paintBorder();
    void setUpNativeWindow();

    QWidget* m_window;
    TitleBar* m_titleBar;
};

/// Gives a WindowFrame to every main window and dialog when it is about to be shown.
/// On Windows it also keeps the system behavior: snapping to sides, shadow, resizing by the edges.
class WindowFrames : public QObject, public QAbstractNativeEventFilter {
    Q_OBJECT

   public:
    explicit WindowFrames(QObject* parent);
    ~WindowFrames() override;

    bool nativeEventFilter(const QByteArray& type, void* message, qintptr* result) override;

   protected:
    bool eventFilter(QObject* watched, QEvent* event) override;

   private:
    friend class WindowFrame;
    static inline QHash<quintptr, WindowFrame*> s_frames;
};
