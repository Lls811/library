#include "include/team1_books/bookservice.h"

#include "include/database/librarydatabase.h"

namespace Library::Team1 {
namespace {

int indexOfKind(const QList<Kind> &kinds, int kindId)
{
    for (int i = 0; i < int(kinds.size()); ++i) {
        if (kinds.at(i).id == kindId) {
            return i;
        }
    }
    return -1;
}

} // namespace

KindService::KindService(QList<Kind> &kindList, QList<Book> &bookList)
    : kinds(kindList), books(bookList)
{
}

QList<Kind> KindService::listKinds(bool enabledOnly) const
{
    QList<Kind> result;
    for (const auto &kind : kinds) {
        if (enabledOnly && !kind.enabled) {
            continue;
        }
        result.append(kind);
    }
    return result;
}

OperationResult KindService::saveKind(const Kind &kind)
{
    Kind candidate = kind;
    candidate.code = candidate.code.trimmed();
    candidate.name = candidate.name.trimmed();
    candidate.description = candidate.description.trimmed();

    if (candidate.code.isEmpty()) {
        return OperationResult::failure(QStringLiteral("分类编码不能为空。"));
    }
    if (candidate.name.isEmpty()) {
        return OperationResult::failure(QStringLiteral("分类名称不能为空。"));
    }

    const bool isNew = candidate.id <= 0;
    const int index = isNew ? -1 : indexOfKind(kinds, candidate.id);
    if (!isNew && index < 0) {
        return OperationResult::failure(QStringLiteral("分类不存在，无法编辑。"));
    }

    // 编码和名称都不区分大小写唯一，避免出现“CS”和“cs”两个分类。
    for (int i = 0; i < int(kinds.size()); ++i) {
        if (i == index) {
            continue;
        }
        if (kinds.at(i).code.compare(candidate.code, Qt::CaseInsensitive) == 0) {
            return OperationResult::failure(
                QStringLiteral("分类编码“%1”已被使用。").arg(candidate.code));
        }
        if (kinds.at(i).name.compare(candidate.name, Qt::CaseInsensitive) == 0) {
            return OperationResult::failure(
                QStringLiteral("分类名称“%1”已被使用。").arg(candidate.name));
        }
    }

    if (isNew) {
        candidate.id = nextKindId();
        if (database) {
            const auto saved = database->saveKindRecord(candidate);
            if (!saved.ok) {
                return saved;
            }
        }
        kinds.append(candidate);
        return OperationResult::success(
            QStringLiteral("分类“%1”已新增，编号 %2。").arg(candidate.name).arg(candidate.id));
    }

    // 分类改名时同步更新图书的 category 字段，避免图书“找不到分类”。
    const auto oldName = kinds.at(index).name;
    const bool renamed = oldName != candidate.name;
    if (database) {
        const auto saved = database->saveKindRecord(candidate, oldName, &kinds.at(index));
        if (!saved.ok) {
            return saved;
        }
    }
    if (renamed) {
        for (auto &book : books) {
            if (book.category.compare(oldName, Qt::CaseInsensitive) == 0) {
                book.category = candidate.name;
            }
        }
    }

    kinds[index] = candidate;
    if (renamed) {
        return OperationResult::success(
            QStringLiteral("分类“%1”已保存，%2 种图书的分类已同步更新。")
                .arg(candidate.name)
                .arg(bookCount(candidate.name)));
    }
    return OperationResult::success(QStringLiteral("分类“%1”已保存。").arg(candidate.name));
}

OperationResult KindService::disableKind(int kindId)
{
    const int index = indexOfKind(kinds, kindId);
    if (index < 0) {
        return OperationResult::failure(QStringLiteral("分类不存在，无法停用。"));
    }
    if (!kinds.at(index).enabled) {
        return OperationResult::success(QStringLiteral("分类已经处于停用状态。"));
    }

    const auto name = kinds.at(index).name;
    const int affected = bookCount(name);
    if (database) {
        const auto saved = database->setKindEnabled(kindId, false);
        if (!saved.ok) {
            return saved;
        }
    }
    kinds[index].enabled = false;
    return OperationResult::success(
        QStringLiteral("分类“%1”已停用，该分类下现有 %2 种在架图书（仍可查询和编辑）。")
            .arg(name)
            .arg(affected));
}

OperationResult KindService::enableKind(int kindId)
{
    const int index = indexOfKind(kinds, kindId);
    if (index < 0) {
        return OperationResult::failure(QStringLiteral("分类不存在，无法启用。"));
    }
    if (kinds.at(index).enabled) {
        return OperationResult::success(QStringLiteral("分类已经处于启用状态。"));
    }

    const auto name = kinds.at(index).name;
    if (database) {
        const auto saved = database->setKindEnabled(kindId, true);
        if (!saved.ok) {
            return saved;
        }
    }
    kinds[index].enabled = true;
    return OperationResult::success(QStringLiteral("分类“%1”已启用。").arg(name));
}

OperationResult KindService::removeKind(int kindId)
{
    const int index = indexOfKind(kinds, kindId);
    if (index < 0) {
        return OperationResult::failure(QStringLiteral("分类不存在，无法删除。"));
    }

    const auto name = kinds.at(index).name;
    int count = 0;
    for (const auto &book : books) {
        if (book.category.compare(name, Qt::CaseInsensitive) == 0) {
            ++count;
        }
    }
    if (count > 0) {
        return OperationResult::failure(
            QStringLiteral("分类“%1”仍被 %2 种图书使用，不能删除；请先修改图书分类。")
                .arg(name)
                .arg(count));
    }

    if (database) {
        const auto removed = database->removeKindRecord(kinds.at(index));
        if (!removed.ok) {
            return removed;
        }
    }
    kinds.removeAt(index);
    return OperationResult::success(QStringLiteral("分类“%1”已删除。").arg(name));
}

const Kind *KindService::findKind(int kindId) const
{
    const int index = indexOfKind(kinds, kindId);
    return index < 0 ? nullptr : &kinds.at(index);
}

const Kind *KindService::findKindByName(const QString &name) const
{
    const auto target = name.trimmed();
    if (target.isEmpty()) {
        return nullptr;
    }
    for (const auto &kind : kinds) {
        if (kind.name.compare(target, Qt::CaseInsensitive) == 0) {
            return &kind;
        }
    }
    return nullptr;
}

int KindService::bookCount(const QString &kindName) const
{
    const auto target = kindName.trimmed();
    int count = 0;
    for (const auto &book : books) {
        if (book.archived) {
            continue;
        }
        if (book.category.compare(target, Qt::CaseInsensitive) == 0) {
            ++count;
        }
    }
    return count;
}

int KindService::nextKindId() const
{
    int maxId = 0;
    for (const auto &kind : kinds) {
        maxId = qMax(maxId, kind.id);
    }
    return maxId + 1;
}

} // namespace Library::Team1
