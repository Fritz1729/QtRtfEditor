#include "ToolbarBuilder.h"
#include <QColorDialog>
#include <QFontComboBox>
#include <QSpinBox>
#include <QToolButton>
#include <QMenu>
#include <QAction>
#include <QIcon>
#include <RichTextEdit/RichTextEdit.h>

ToolbarBuilder::ToolbarBuilder(QToolBar* toolbar, DemoWindow* pWindow)
    : _pToolbar(toolbar)
    , _pWindow(pWindow)
{
}

ToolbarBuilder::~ToolbarBuilder() = default;

void ToolbarBuilder::Build() {
    _pToolbar->setIconSize({20, 20});

    BuildFontControls();
    _pToolbar->addSeparator();
    BuildUndoRedoControls();
    _pToolbar->addSeparator();
    BuildFormatControls();
    _pToolbar->addSeparator();
    BuildColorControls();
    _pToolbar->addSeparator();
    BuildAlignmentControls();
    _pToolbar->addSeparator();
    BuildIndentControls();
    _pToolbar->addSeparator();
    BuildSpecialCharControls();
    _pToolbar->addSeparator();
    BuildWordWrapControl();
    _pToolbar->addSeparator();
    BuildProtectionControl();
}

void ToolbarBuilder::BuildFontControls() {
    QFontComboBox* pFontComboBox = new QFontComboBox(_pToolbar);
    _pToolbar->addWidget(pFontComboBox);
    QObject::connect(pFontComboBox, &QFontComboBox::currentFontChanged, _pWindow,
        [pWindow = _pWindow](const QFont& font) {
            QTextCharFormat fmt;
            fmt.setFontFamilies({font.family()});
            pWindow->MergeFormatOnSelection(fmt);
        });

    QSpinBox* pFontSize = new QSpinBox(_pToolbar);
    pFontSize->setRange(6, 96);
    pFontSize->setValue(12);
    pFontSize->setFixedWidth(56);
    _pToolbar->addWidget(pFontSize);
    QObject::connect(pFontSize, qOverload<int>(&QSpinBox::valueChanged), _pWindow,
        [pWindow = _pWindow](int size) {
            QTextCharFormat fmt;
            fmt.setFontPointSize(static_cast<double>(size));
            pWindow->MergeFormatOnSelection(fmt);
        });
}

void ToolbarBuilder::BuildUndoRedoControls() {
    QAction* pUndo = _pToolbar->addAction(QIcon::fromTheme("edit-undo"), "Undo");
    pUndo->setShortcut(Qt::CTRL | Qt::Key_Z);
    QObject::connect(pUndo, &QAction::triggered, _pWindow->Editor(), &QTextEdit::undo);

    QAction* pRedo = _pToolbar->addAction(QIcon::fromTheme("edit-redo"), "Redo");
    pRedo->setShortcut(Qt::CTRL | Qt::Key_Y);
    QObject::connect(pRedo, &QAction::triggered, _pWindow->Editor(), &QTextEdit::redo);
}

void ToolbarBuilder::BuildFormatControls() {
    QAction* pBold = _pToolbar->addAction(QIcon::fromTheme("format-text-bold"), "Bold");
    pBold->setCheckable(true);
    pBold->setShortcut(Qt::CTRL | Qt::Key_B);
    QObject::connect(pBold, &QAction::toggled, _pWindow, &DemoWindow::ToggleBold);

    QAction* pItalic = _pToolbar->addAction(QIcon::fromTheme("format-text-italic"), "Italic");
    pItalic->setCheckable(true);
    pItalic->setShortcut(Qt::CTRL | Qt::Key_I);
    QObject::connect(pItalic, &QAction::toggled, _pWindow, &DemoWindow::ToggleItalic);

    QAction* pUnderline = _pToolbar->addAction(QIcon::fromTheme("format-text-underline"), "Underline");
    pUnderline->setCheckable(true);
    pUnderline->setShortcut(Qt::CTRL | Qt::Key_U);
    QObject::connect(pUnderline, &QAction::toggled, _pWindow, &DemoWindow::ToggleUnderline);

    QAction* pStrikethrough = _pToolbar->addAction(QIcon::fromTheme("format-text-strikethrough"), "Strikethrough");
    pStrikethrough->setCheckable(true);
    QObject::connect(pStrikethrough, &QAction::toggled, _pWindow, &DemoWindow::ToggleStrikethrough);

    QAction* pSuperscript = _pToolbar->addAction("Superscript");
    pSuperscript->setCheckable(true);
    QObject::connect(pSuperscript, &QAction::toggled, _pWindow, &DemoWindow::ToggleSuperscript);

    QAction* pSubscript = _pToolbar->addAction("Subscript");
    pSubscript->setCheckable(true);
    QObject::connect(pSubscript, &QAction::toggled, _pWindow, &DemoWindow::ToggleSubscript);
}

void ToolbarBuilder::BuildColorActions(QMenu* pMenu, bool isTextColor) {
    auto applyColor = [pWindow = _pWindow, isTextColor](const QColor& color) {
        QTextCharFormat fmt;
        if (isTextColor) {
            fmt.setForeground(color);
        } else {
            fmt.setBackground(color);
        }
        pWindow->MergeFormatOnSelection(fmt);
    };

    const std::vector<std::pair<QString, QString>> colors = {
        {"Black", "#000000"}, {"White", "#FFFFFF"},
        {"Red", "#FF0000"}, {"Green", "#008000"},
        {"Blue", "#0000FF"}, {"Yellow", "#FFFF00"},
        {"Cyan", "#00FFFF"}, {"Magenta", "#FF00FF"},
    };

    for (const auto& [name, hex] : colors) {
        QAction* pAction = pMenu->addAction(name);
        QObject::connect(pAction, &QAction::triggered, _pWindow, [applyColor, hex] {
            applyColor(QColor(hex));
        });
    }

    QAction* pCustom = pMenu->addAction("Custom...");
    QObject::connect(pCustom, &QAction::triggered, _pWindow, [applyColor, isTextColor, pWindow = _pWindow] {
        QColor color = QColorDialog::getColor(isTextColor ? Qt::black : Qt::yellow, pWindow);
        if (color.isValid()) {
            applyColor(color);
        }
    });
}

void ToolbarBuilder::BuildColorControls() {
    QToolButton* pTextColorBtn = new QToolButton(_pToolbar);
    pTextColorBtn->setText("A");
    pTextColorBtn->setPopupMode(QToolButton::InstantPopup);
    QMenu* pTextColorMenu = new QMenu(pTextColorBtn);
    pTextColorBtn->setMenu(pTextColorMenu);
    pTextColorBtn->setAutoRaise(true);
    _pToolbar->addWidget(pTextColorBtn);
    BuildColorActions(pTextColorMenu, true);

    QToolButton* pBgColorBtn = new QToolButton(_pToolbar);
    pBgColorBtn->setText("A");
    pBgColorBtn->setStyleSheet("background-color: #FF0; padding: 2px; border: 1px solid #999; border-radius: 2px;");
    pBgColorBtn->setPopupMode(QToolButton::InstantPopup);
    QMenu* pBgColorMenu = new QMenu(pBgColorBtn);
    pBgColorBtn->setMenu(pBgColorMenu);
    pBgColorBtn->setAutoRaise(true);
    _pToolbar->addWidget(pBgColorBtn);
    BuildColorActions(pBgColorMenu, false);
}

void ToolbarBuilder::BuildAlignmentControls() {
    QAction* pAlignLeft = _pToolbar->addAction(QIcon::fromTheme("format-justify-left"), "Left");
    pAlignLeft->setCheckable(true);
    pAlignLeft->setChecked(true);
    QObject::connect(pAlignLeft, &QAction::triggered, _pWindow, [pWindow = _pWindow] { pWindow->ApplyAlignment(Qt::AlignLeft); });

    QAction* pAlignCenter = _pToolbar->addAction(QIcon::fromTheme("format-justify-center"), "Center");
    pAlignCenter->setCheckable(true);
    QObject::connect(pAlignCenter, &QAction::triggered, _pWindow, [pWindow = _pWindow] { pWindow->ApplyAlignment(Qt::AlignHCenter); });

    QAction* pAlignRight = _pToolbar->addAction(QIcon::fromTheme("format-justify-right"), "Right");
    pAlignRight->setCheckable(true);
    QObject::connect(pAlignRight, &QAction::triggered, _pWindow, [pWindow = _pWindow] { pWindow->ApplyAlignment(Qt::AlignRight); });

    QAction* pAlignJustify = _pToolbar->addAction(QIcon::fromTheme("format-justify-fill"), "Justify");
    pAlignJustify->setCheckable(true);
    QObject::connect(pAlignJustify, &QAction::triggered, _pWindow, [pWindow = _pWindow] { pWindow->ApplyAlignment(Qt::AlignJustify); });
}

void ToolbarBuilder::BuildIndentControls() {
    QAction* pIndentDecrease = _pToolbar->addAction(QIcon::fromTheme("list-indent-less"), "Decrease indent");
    QObject::connect(pIndentDecrease, &QAction::triggered, _pWindow, [pWindow = _pWindow] { pWindow->ApplyIndent(-10); });

    QAction* pIndentIncrease = _pToolbar->addAction(QIcon::fromTheme("list-indent-more"), "Increase indent");
    QObject::connect(pIndentIncrease, &QAction::triggered, _pWindow, [pWindow = _pWindow] { pWindow->ApplyIndent(10); });
}

void ToolbarBuilder::BuildSpecialCharControls() {
    QToolButton* pSpecialChar = new QToolButton(_pToolbar);
    pSpecialChar->setText("\u2022");
    pSpecialChar->setPopupMode(QToolButton::InstantPopup);
    QMenu* pSpecialCharMenu = new QMenu(pSpecialChar);
    pSpecialChar->setMenu(pSpecialCharMenu);
    pSpecialChar->setAutoRaise(true);
    _pToolbar->addWidget(pSpecialChar);

    const std::vector<std::pair<QChar, QString>> chars = {
        {QChar(0x2022), QString::fromUtf8("\u2022 Bullet")},
        {QChar(0x2014), QString::fromUtf8("\u2014 Em dash")},
        {QChar(0x2013), QString::fromUtf8("\u2013 En dash")},
        {QChar(0x2018), QString::fromUtf8("\u2018 Left quote")},
        {QChar(0x2019), QString::fromUtf8("\u2019 Right quote")},
        {QChar(0x201C), QString::fromUtf8("\u201C Left double quote")},
        {QChar(0x201D), QString::fromUtf8("\u201D Right double quote")},
    };
    for (const auto& [ch, label] : chars) {
        QAction* pAction = pSpecialCharMenu->addAction(label);
        QObject::connect(pAction, &QAction::triggered, _pWindow, [pWindow = _pWindow, ch] {
            pWindow->InsertSpecialChar(ch);
        });
    }
}

void ToolbarBuilder::BuildWordWrapControl() {
    QAction* pWordWrap = new QAction(QIcon::fromTheme("view-wrap-text"), "Word Wrap");
    pWordWrap->setCheckable(true);
    pWordWrap->setChecked(false);
    QObject::connect(pWordWrap, &QAction::toggled, _pWindow, &DemoWindow::ToggleWordWrap);
    _pToolbar->addAction(pWordWrap);
}

void ToolbarBuilder::BuildProtectionControl() {
    QAction* setProt = _pToolbar->addAction(QIcon::fromTheme("object-lock"), "Set protection...");
    QObject::connect(setProt, &QAction::triggered, _pWindow, &DemoWindow::SetProtection);
}
