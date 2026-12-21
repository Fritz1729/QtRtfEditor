#pragma once

#include <memory>

#include <QMainWindow>
#include <QFont>
#include <RichTextEdit/RichTextEdit.h>

class ToolbarBuilder;
class MenuBuilder;
class RecentFileHandler;

class DemoWindow : public QMainWindow {
    Q_OBJECT

public:
    explicit DemoWindow(QWidget* parent = nullptr);
    ~DemoWindow() override;

    Rte::RichTextEdit* Editor() { return &_editor; }
    void LoadFromFile(const QString& path);
    QMenu* RecentFilesMenu() const;
    QStatusBar* StatusBar() { return statusBar(); }

public slots:
    void MergeFormatOnSelection(const QTextCharFormat& format);
    void ApplyAlignment(Qt::Alignment alignment);
    void ApplyIndent(int delta);
    void InsertSpecialChar(QChar c);
    void ToggleWordWrap(bool checked);
    void ToggleBold(bool checked);
    void ToggleItalic(bool checked);
    void ToggleUnderline(bool checked);
    void ToggleStrikethrough(bool checked);
    void ToggleSuperscript(bool checked);
    void ToggleSubscript(bool checked);
    void LoadFile();
    void SaveFile();
    void ClearRecentFiles();
    void SetProtection();

private:
    template<typename Fn>
    void applyFormatOnSelection(Fn fn) {
        QTextCursor cursor = _editor.textCursor();
        if (cursor.hasSelection()) {
            QTextCharFormat fmt = cursor.charFormat();
            fn(fmt);
            cursor.mergeCharFormat(fmt);
            _editor.setTextCursor(cursor);
        }
    }

    Rte::RichTextEdit _editor;
    std::unique_ptr<ToolbarBuilder> _upToolbarBuilder;
    std::unique_ptr<MenuBuilder> _upMenuBuilder;
    // QObject owned by its parent (this); a non-owning view.
    RecentFileHandler* _pRecentFileHandler = nullptr;
};
