#include "RtfExportContext.h"

#include <QBuffer>
#include <QByteArray>
#include <QImage>
#include <QTextDocument>
#include <QUrl>

using namespace std;

namespace Rte {

void EmitPictHeader(ostringstream& out, const QString& blipTag, qreal width, qreal height) {
    out << "{\\pict\\" << blipTag.toStdString() << " ";
    // \picwgoal/\pichgoal are in twips (1/20 point), not half-points
    int picwgoal = PointsToTwips(width);
    int pichgoal = PointsToTwips(height);
    if (picwgoal > 0) out << "\\picwgoal" << picwgoal;
    if (pichgoal > 0) out << "\\pichgoal" << pichgoal;
    out << ' ';
}

string EmitImageAsPict(const QTextDocument& doc, const QString& name,
                                      qreal width, qreal height) {
    // Extract counter from name (e.g., "rtfimage://1.png" -> "1")
    int counter = 0;
    int lastSlash = name.lastIndexOf('/');
    if (lastSlash >= 0) {
        QString mid = name.mid(lastSlash + 1);
        mid = mid.split('.').first();
        counter = mid.toInt();
    }

    // Look up stored format (jpg, png, bmp)
    QString fmtPropName = QString("rtfImageFormat://img%1").arg(counter);
    QVariant fmtVariant = doc.property(qPrintable(fmtPropName));
    QString fmt = "png";
    if (fmtVariant.canConvert<QString>()) {
        fmt = fmtVariant.toString();
    }

    const RtfImageFormat imageFormat = ImageFormatFromString(fmt.toStdString());
    const QString blipTag = ImageFormatBlipTag(imageFormat);

    // Path 1: Check if we have a stored hex string (byte-identical roundtrip)
    QString propName = QString("rtfPictHex://img%1").arg(counter);
    QVariant hexVariant = doc.property(qPrintable(propName));
    if (hexVariant.canConvert<QString>()) {
        QString hexStr = hexVariant.toString();
        ostringstream out;
        EmitPictHeader(out, blipTag, width, height);
        out << hexStr.toStdString();
        out << '}';
        return out.str();
    }

    // Path 2: Re-encode from binary data (e.g., pasted/dropped images)
    QImage image;
    QByteArray raw = doc.resource(QTextDocument::ImageResource, QUrl(name)).toByteArray();
    image.loadFromData(raw);
    if (image.isNull()) return "";

    QByteArray encodedData;
    QString encFormat = "PNG";
    if (imageFormat == RtfImageFormat::Jpeg) {
        encFormat = "JPEG";
    } else if (imageFormat == RtfImageFormat::Bmp) {
        encFormat = "BMP";
    }
    QBuffer buffer(&encodedData);
    buffer.open(QIODevice::WriteOnly);
    image.save(&buffer, qPrintable(encFormat));

    ostringstream out;
    EmitPictHeader(out, blipTag, width, height);
    out << encodedData.toHex().data();
    out << "}";
    return out.str();
}

} // namespace Rte
