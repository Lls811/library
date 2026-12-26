#include "presentation/widgets/bookcover.h"

#include "domain/Book.h"
#include "presentation/style/styletokens.h"

#include <QBuffer>
#include <QFileInfo>
#include <QHash>
#include <QImage>
#include <QImageReader>
#include <QImageWriter>
#include <QPainter>
#include <QPixmapCache>
#include <algorithm>

namespace Library::Presentation::BookCover {
namespace {

constexpr int kMaxWidth = 800;
constexpr int kMaxHeight = 1200;
constexpr int kMaxBytes = 4 * 1024 * 1024;

// 只暴露适合作为封面的常见格式；cur/xbm/xpm 等更多是图标/位图格式，
// 即便 Qt 能解码也不列入文件选择器。
QStringList candidateFormats()
{
    return {QStringLiteral("png"), QStringLiteral("jpg"), QStringLiteral("jpeg"),
            QStringLiteral("jfif"), QStringLiteral("bmp"), QStringLiteral("gif"),
            QStringLiteral("webp"), QStringLiteral("tif"), QStringLiteral("tiff"),
            QStringLiteral("ico"), QStringLiteral("avif")};
}

QString readError(const QString &path, const QString &detail)
{
    const QString suffix = QFileInfo(path).suffix().toUpper();
    QString reason = detail;
    if (reason.isEmpty()) reason = QStringLiteral("格式不受支持或文件已损坏");
    else if (reason.contains(QStringLiteral("Unsupported image format"), Qt::CaseInsensitive)) {
        reason = QStringLiteral("当前 Qt 缺少该格式的解码插件");
    }
    QString message = QStringLiteral("无法读取%1（%2）。当前支持的图片格式：%3。")
                          .arg(suffix.isEmpty() ? QStringLiteral("该图片")
                                                : QStringLiteral("%1 图片").arg(suffix),
                               reason, formatsText());
    if (suffix == QStringLiteral("WEBP") && !formatsText().contains(QStringLiteral("WEBP"))) {
        message += QStringLiteral(" WEBP 图片请先另存为 PNG 或 JPG 再上传。");
    }
    return message;
}

// 输出字节必须能被任何客户端解码：PNG 是 Qt 内置格式（无需插件），优先使用；
// 超过大小上限时依次尝试 JPEG 编码与等比缩小，直到满足 4 MB。
QByteArray encodeCover(QImage image)
{
    const auto writers = QImageWriter::supportedImageFormats();
    const bool hasJpegWriter = writers.contains(QByteArrayLiteral("jpeg"))
                               || writers.contains(QByteArrayLiteral("jpg"));
    for (int step = 0; step < 6; ++step) {
        QImage candidate = image;
        if (step > 0) {
            const double factor = 1.0 - 0.15 * step;
            candidate = image.scaled(QSize(std::max(1, int(image.width() * factor)),
                                          std::max(1, int(image.height() * factor))),
                                     Qt::KeepAspectRatio, Qt::SmoothTransformation);
        }
        QByteArray png;
        QBuffer pngBuffer(&png);
        pngBuffer.open(QIODevice::WriteOnly);
        if (candidate.save(&pngBuffer, "PNG") && png.size() <= kMaxBytes) return png;
        if (!hasJpegWriter) continue;
        for (const int quality : {86, 72, 58}) {
            QByteArray jpeg;
            QBuffer jpegBuffer(&jpeg);
            jpegBuffer.open(QIODevice::WriteOnly);
            if (candidate.save(&jpegBuffer, "JPEG", quality) && jpeg.size() <= kMaxBytes) {
                return jpeg;
            }
        }
    }
    return {};
}

} // namespace

QStringList supportedFormats()
{
    const auto available = QImageReader::supportedImageFormats();
    QStringList result;
    for (const auto &format : candidateFormats()) {
        if (available.contains(format.toLatin1()) && !result.contains(format)) {
            result.append(format);
        }
    }
    // PNG 由 QtGui 内置支持，任何环境都能解码，必须始终可用。
    if (!result.contains(QStringLiteral("png"))) result.prepend(QStringLiteral("png"));
    return result;
}

QString fileFilter()
{
    QStringList patterns;
    for (const auto &format : supportedFormats()) {
        patterns.append(QStringLiteral("*.") + format);
    }
    return QStringLiteral("图片文件 (%1)").arg(patterns.join(QLatin1Char(' ')));
}

QString formatsText()
{
    QStringList upper;
    for (const auto &format : supportedFormats()) upper.append(format.toUpper());
    return upper.join(QStringLiteral("、"));
}

QPixmap pixmap(const Book &book, const QSize &fallbackSize,
               const QString &placeholder)
{
    QPixmap cover;
    if (!book.coverData.isEmpty()) {
        // 同一份入库字节只解码一次，列表/详情/工作台重复刷新时直接命中缓存。
        const QString key = QStringLiteral("library-cover-%1-%2")
                                .arg(book.id).arg(qHash(book.coverData));
        if (!QPixmapCache::find(key, &cover)) {
            cover.loadFromData(book.coverData);
            if (!cover.isNull()) QPixmapCache::insert(key, cover);
        }
    }
    // 迁移前旧库可能只保存了本地路径：有可读文件仍可显示，避免升级后封面消失。
    if (cover.isNull() && !book.coverPath.isEmpty()) {
        const QFileInfo info(book.coverPath);
        if (info.isFile()) cover.load(book.coverPath);
    }
    if (cover.isNull()) {
        cover = QPixmap(fallbackSize);
        cover.fill(Tokens::Soft);
        if (!placeholder.isEmpty()) {
            QPainter painter(&cover);
            painter.setPen(Tokens::Heading);
            painter.drawText(cover.rect().adjusted(8, 8, -8, -8), Qt::AlignCenter,
                             placeholder);
        }
    }
    return cover;
}

QByteArray fromFile(const QString &path, QString *error)
{
    if (error) error->clear();
    if (path.trimmed().isEmpty()) {
        if (error) *error = QStringLiteral("请先选择一张本地图片。");
        return {};
    }
    QImageReader reader(path);
    reader.setAutoTransform(true);  // 手机拍摄的 JPG 常带 EXIF 旋转信息
    if (!reader.canRead()) {
        if (error) *error = readError(path, reader.errorString());
        return {};
    }
    QImage image = reader.read();
    if (image.isNull()) {
        if (error) *error = readError(path, reader.errorString());
        return {};
    }
    if (image.width() > kMaxWidth || image.height() > kMaxHeight) {
        image = image.scaled(QSize(kMaxWidth, kMaxHeight), Qt::KeepAspectRatio,
                             Qt::SmoothTransformation);
    }
    if (image.hasAlphaChannel()) {
        // 透明通道铺白底，避免转成 JPEG 时透明区域变成黑块。
        QImage flattened(image.size(), QImage::Format_RGB32);
        flattened.fill(Qt::white);
        QPainter painter(&flattened);
        painter.drawImage(0, 0, image);
        painter.end();
        image = flattened;
    }
    const QByteArray bytes = encodeCover(image);
    if (bytes.isEmpty()) {
        if (error) *error = QStringLiteral("图片过大或编码失败，请更换较小的图片后重试。");
        return {};
    }
    // 上传前自检：只有确实能被解码的字节才允许入库，杜绝「保存成功但不显示」。
    if (QImage::fromData(bytes).isNull()) {
        if (error) *error = QStringLiteral("图片编码结果无法解码，请更换图片后重试。");
        return {};
    }
    return bytes;
}

} // namespace Library::Presentation::BookCover
