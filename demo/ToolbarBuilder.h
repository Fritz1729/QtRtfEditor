#pragma once

#include <QToolBar>

#include "DemoWindow.h"

class QMenu;

class ToolbarBuilder {
public:
    ToolbarBuilder(QToolBar* toolbar, DemoWindow* pWindow);
    ~ToolbarBuilder();
    void Build();

private:
    void BuildFontControls();
    void BuildFormatControls();
    void BuildColorControls();
    void BuildColorActions(QMenu* pMenu, bool isTextColor);
    void BuildAlignmentControls();
    void BuildIndentControls();
    void BuildSpecialCharControls();
    void BuildWordWrapControl();
    void BuildProtectionControl();
    void BuildUndoRedoControls();

    QToolBar* _pToolbar;
    DemoWindow* _pWindow;
};
