#pragma once

class QWidget;
class QString;

namespace Info::Profile::LocalMods {

void ShowEditor(QWidget *parent);
[[nodiscard]] bool PostChatNote(const QString &text);

} // namespace Info::Profile::LocalMods
