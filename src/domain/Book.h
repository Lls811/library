#ifndef LIBRARY_DOMAIN_BOOK_H
#define LIBRARY_DOMAIN_BOOK_H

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
    QString coverPath;
    QString location;
    QStringList tags;
    bool archived = false;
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
