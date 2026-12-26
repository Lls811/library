#ifndef LIBRARY_PRESENTATION_WIDGETS_BOOKCOVER_H
#define LIBRARY_PRESENTATION_WIDGETS_BOOKCOVER_H

// 图书封面统一渲染/编码入口：封面图片保存在数据库 books.cover_data 中，
// 各页面只依赖 Book 携带的字节，不再依赖客户端本地文件路径。

#include <QByteArray>
#include <QPixmap>
#include <QSize>
#include <QString>
#include <QStringList>

struct Book;

namespace Library::Presentation::BookCover {

// 优先使用数据库字节；兼容旧库中仍然只有本地路径的封面。
// 两者都不可用时使用统一占位图，placeholder 可为空（纯色占位）。
QPixmap pixmap(const Book &book, const QSize &fallbackSize,
               const QString &placeholder = QStringLiteral("暂无封面"));

// 运行时真正可解码的图片扩展名（小写）。不同 Qt 安装的 imageformats 插件不同，
// 界面必须以此为准，避免把本机不支持的格式（如缺少 qwebp 时的 WEBP）列进过滤器。
QStringList supportedFormats();
// 供 QFileDialog 使用的过滤器，例如「图片文件 (*.png *.jpg ...)」。
QString fileFilter();
// 供提示与错误信息使用的可读格式清单，例如「PNG、JPG、BMP」。
QString formatsText();

// 从图片文件读取、等比缩放并编码为适合入库的字节；失败时返回空并填充 error。
// 返回值保证能被 Qt 内置的 PNG 解码器（或可用的 JPEG 插件）解出，做到「能上传即可显示」。
QByteArray fromFile(const QString &path, QString *error = nullptr);

} // namespace Library::Presentation::BookCover

#endif
