#include <QApplication>

#include <RichTextEdit/RichTextEdit.h>

#include <string>

int main(int argc, char** argv)
{
    QApplication app(argc, argv);

    Rte::RichTextEdit editor;
    editor.Load(R"({\rtf1\ansi{\b Bold}{\b0 normal}})", Rte::FormatMode::Rtf);
    const std::string saved = editor.Save(Rte::FormatMode::Rtf);

    if (saved.find("Bold") == std::string::npos)
        return 1;

    return 0;
}
