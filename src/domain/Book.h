#ifndef LIBRARY_DOMAIN_BOOK_H
#define LIBRARY_DOMAIN_BOOK_H

#include <QByteArray>
#include <QDate>
#include <QString>
#include <QStringList>

// 图书
struct Book {
    int id = 0;
    QString title;
    QString author;
    QString category; // 图书的分类。
    int total = 0; // 数量
    int available = 0; // 还没有被借出去的数量
    QString publisher;
    QString isbn;
    QDate publishedAt;
    int pageCount = 0;
    QString description;
    QString coverPath; // 来源文件名（兼容旧版本地路径，仅用于展示）
    QString location;
    QStringList tags;
    bool archived = false;
    QByteArray coverData; // 封面图片字节，持久化在数据库 books.cover_data 中
    QString version; // 网络编辑时随原始记录返回的版本标识
};

namespace Library {

// 图书分类
struct Kind {
    int id = 0;
    QString code;
    QString name;
    QString description;
    bool enabled = true;
};

} // namespace Library

#endif // LIBRARY_DOMAIN_BOOK_H
