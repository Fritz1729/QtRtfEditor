#include <RichTextEdit.h>
#include <QApplication>
#include <QDir>
#include <QFile>
#include <QDebug>
#include <QFont>
#include <QTest>
#include <QVector>
#include <stdexcept>
#include "RtfCompare.h"
#include "RtfParser.h"

using namespace Rte;

static const char* const kSkippedFiles[] = {
    "font-size-pntext-order.rtf",  // \fs before \pntext — format preservation across pntext boundary
    "tables-merged.rtf",           // \clmrg — merged cells out of scope
    nullptr
};

static bool IsSkipped(const QString& filename) {
    for (int i = 0; kSkippedFiles[i]; ++i) {
        if (filename == QString::fromUtf8(kSkippedFiles[i])) return true;
    }
    return false;
}

struct RoundtripResult {
    bool unsupported = false;
    bool outputUnsupported = false;
    bool passed = false;
    bool exception = false;
    std::string reason;
};

class TestRoundtrip : public QObject {
    Q_OBJECT

private slots:
    void TestRtfSuite();
    void cleanupTestCase();

public:
    void SetCustomDir(const QString& dir) { _customDir = dir; }

private:
    void RunFromCustomDir(const QString& dirPath);
    RoundtripResult RunRoundtripOnMainThread(const std::string& original);

    int _pass = 0;
    int _fail = 0;
    int _skip = 0;
    int _exception = 0;
    QString _customDir;
};

static bool HasUnknownTags(const std::string& rtf) {
    try {
        RtfDocument doc = RtfParser{}.Parse(rtf);
        if (!doc.unknownTags.empty()) {
            for (const auto& tag : doc.unknownTags) {
                qDebug() << "  UNKNOWN TAG:" << QString::fromStdString(tag);
            }
        }
        return !doc.unknownTags.empty();
    } catch (...) {
        // Iteration limit or crash — counts as unsupported
        qDebug() << "  UNKNOWN TAG: exception during Parse";
        return true;
    }
}

static std::string ReadFile(const std::string& path) {
    QFile file(QString::fromStdString(path));
    if (!file.exists()) {
        throw std::runtime_error(("File not found: " + path).c_str());
    }
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        throw std::runtime_error(file.errorString().toStdString().c_str());
    }
    return file.readAll().toStdString();
}

RoundtripResult TestRoundtrip::RunRoundtripOnMainThread(const std::string& original) {
    RoundtripResult r;
    try {
        Rte::RichTextEdit editor;
        editor.Load(original, Rte::FormatMode::Rtf);
        std::string saved = editor.Save(Rte::FormatMode::Rtf);

        RtfDocument doc = RtfParser{}.Parse(saved);
        if (!doc.unknownTags.empty()) {
            r.outputUnsupported = true;
            return r;
        }

        std::string reason;
        RtfCompareResult cmp = CompareRtf(original, saved, reason);
        r.passed = (cmp == RtfCompareResult::Identical);
        r.reason = std::move(reason);
    } catch (...) {
        r.exception = true;
    }
    return r;
}

static void ReportCase(const QString& filename, const char* result) {
    qDebug().noquote() << "[" << result << "]" << filename;
}

void TestRoundtrip::TestRtfSuite() {
    RunFromCustomDir(_customDir);
}

void TestRoundtrip::RunFromCustomDir(const QString& dirPath) {
    QDir dir(dirPath);
    QStringList files = dir.entryList(QStringList() << "*.rtf", QDir::Files);

    if (files.isEmpty()) {
        QFAIL(qPrintable("No .rtf files found in " + dirPath));
    }

    _pass = 0;
    _fail = 0;
    _skip = 0;
    _exception = 0;

    for (int i = 0; i < files.size(); ++i) {
        const QString& filename = files[i];

        if (IsSkipped(filename)) {
            ReportCase(filename, "SKIP (no Qt roundtrip)");
            _skip++;
            continue;
        }

        QString filepath = dirPath + "/" + filename;

        std::string original;
        try {
            original = ReadFile(filepath.toStdString());
        } catch (const std::exception& e) {
            ReportCase(filename, "EXCEPTION");
            qWarning() << "File:" << filename << ":" << e.what();
            _exception++;
            continue;
        }

        // Skip files with unsupported features (parser iteration limit = unsupported)
        if (HasUnknownTags(original)) {
            ReportCase(filename, "FAIL (unsupported features)");
            _fail++;
            continue;
        }

        RoundtripResult r = RunRoundtripOnMainThread(original);

        if (r.outputUnsupported) {
            ReportCase(filename, "FAIL (output has unsupported features)");
            _fail++;
            continue;
        }

        if (r.exception) {
            ReportCase(filename, "EXCEPTION");
            _exception++;
            continue;
        }

        ReportCase(filename, r.passed ? "PASS" : "FAIL");

        if (!r.passed) {
            qDebug() << "File:" << filename << ":" << QString::fromStdString(r.reason);
        }

        if (r.passed) _pass++;
        else _fail++;
    }

    QVERIFY(_fail == 0);
    QVERIFY(_exception == 0);
}

void TestRoundtrip::cleanupTestCase() {
    qDebug() << "======================================";
    qDebug().noquote() << "Results: " << _pass << " passed, " << _fail
                        << " failed, " << _skip
                        << " skipped, " << _exception
                        << " exceptions";
    qDebug().noquote() << "======================================";
}
// Compute default font family on the main thread before any worker threads are spawned.
// QFont() is not thread-safe and can deadlock when called from a non-main thread on Windows.
static void InitDefaultFontFamily() {
    extern std::string gDefaultFontFamily;
    gDefaultFontFamily = QFont().family().toStdString();
}

static int CustomMain(int argc, char **argv) {
    InitDefaultFontFamily();

    // Split argv into the test-data directory and QtTest options to forward.
    // -maxwarnings is consumed but never forwarded; the test runs unbounded.
    QString testDataDir;
    QVector<QString> forwarded;
    for (int i = 1; i < argc; ++i) {
        const QString arg = QString::fromUtf8(argv[i]);
        if (arg == "-maxwarnings") {
            if (i + 1 < argc)
                ++i;
        } else if (arg.startsWith('-')) {
            forwarded.append(arg);
        } else {
            testDataDir = arg;
        }
    }

    if (testDataDir.isEmpty()) {
        fprintf(stderr, "Usage: %s <testdata-directory>\n", argv[0]);
        return 1;
    }

    {
        QDir dir(testDataDir);
        if (!dir.exists() || !dir.isReadable()) {
            fprintf(stderr, "Test data directory not found or not readable: %s\n", qPrintable(testDataDir));
            return 1;
        }
    }

    // Build the argv handed to QTest: program name plus the forwarded options
    // (the directory is a positional arg for us, not for QTest). Always add an
    // unbounded message log so the roundtrip report is never truncated.
    QStringList qArgs;
    qArgs.append(QString::fromLocal8Bit(argv[0]));
    for (const QString& option : forwarded) {
        qArgs.append(option);
    }
    qArgs.append("-maxwarnings");
    qArgs.append("0");

    int appArgc = qArgs.size();
    QVector<QByteArray> argData(appArgc);
    QVector<char*> appArgv(appArgc);
    for (int i = 0; i < appArgc; ++i) {
        argData[i] = qArgs[i].toUtf8();
        appArgv[i] = argData[i].data();
    }

    QApplication app(appArgc, appArgv.data());
    app.setApplicationName("test_roundtrip");

    TestRoundtrip test;
    test.SetCustomDir(testDataDir);
    return QTest::qExec(&test, appArgc, appArgv.data());
}

int main(int argc, char **argv) {
    return CustomMain(argc, argv);
}

#include "TestRoundtrip.moc"
