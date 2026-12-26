#ifndef LIBRARY_PRESENTATION_STYLE_LOADER_H
#define LIBRARY_PRESENTATION_STYLE_LOADER_H

#include <QString>

class QApplication;

namespace Library::Presentation::Style {

// 从 :/style/*.qss 按依赖顺序拼接全局样式表；资源缺失时返回空串，调用方可安全降级。
QString loadStyleSheet();

// qApp->setStyleSheet(loadStyleSheet())；重复调用是幂等的。
void applyGlobalStyle(QApplication *app = nullptr);

} // namespace Library::Presentation::Style

#endif // LIBRARY_PRESENTATION_STYLE_LOADER_H
