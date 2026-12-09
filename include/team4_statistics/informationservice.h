#ifndef LIBRARY_TEAM4_INFORMATIONSERVICE_H
#define LIBRARY_TEAM4_INFORMATIONSERVICE_H

// 队员 4：系统信息（开闭馆时间、借阅期限、续借次数、逾期罚金）。
// 当前用 QSettings 持久化，保证重启后配置不丢；
// 如果后续要求统一入库，可按 docs/team4_statistics.md 换成 system_settings 表。

#include "../common/library_api.h"

namespace Library::Team4 {

class InformationService final : public IInformationService
{
public:
    InformationService();

    SystemInformation information() const override;
    OperationResult updateInformation(const SystemInformation &information) override;

private:
    void load();
    void save() const;

    SystemInformation current;
};

} // namespace Library::Team4

#endif // LIBRARY_TEAM4_INFORMATIONSERVICE_H
