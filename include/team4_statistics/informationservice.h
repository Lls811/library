#ifndef LIBRARY_TEAM4_INFORMATIONSERVICE_H
#define LIBRARY_TEAM4_INFORMATIONSERVICE_H

// 队员 4：系统信息（开闭馆时间、借阅期限、续借次数、逾期罚金）。

#include "../common/library_api.h"

class LibraryDatabase;

namespace Library::Team4 {

class InformationService final : public IInformationService
{
public:
    InformationService();

    OperationResult attachDatabase(LibraryDatabase *database);
    OperationResult reload();
    SystemInformation information() const override;
    OperationResult updateInformation(const SystemInformation &information) override;

private:
    void load();
    bool save();

    SystemInformation current;
    LibraryDatabase *database = nullptr;
    QString persistenceError;
    bool hasLegacyValues = false;
};

} // namespace Library::Team4

#endif // LIBRARY_TEAM4_INFORMATIONSERVICE_H
