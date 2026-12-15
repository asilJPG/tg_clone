#pragma once

#include "base/basic_types.h"

#include <memory>
#include <optional>

class QString;

namespace Data {
struct UniqueGift;
struct StarGift;
} // namespace Data

namespace Window {
class SessionController;
} // namespace Window

namespace Info::Profile::LocalMods {

void ShowLocalModsBox();
[[nodiscard]] bool IsLocalNft(const Data::UniqueGift &unique);
void ShowLocalTransfer(
	not_null<Window::SessionController*> window,
	std::shared_ptr<Data::UniqueGift> unique);
void ShowLocalGiftTransfer(
	not_null<Window::SessionController*> window,
	const Data::StarGift &info,
	int line);
[[nodiscard]] std::optional<Data::StarGift> LocalStarGiftById(uint64 id);
[[nodiscard]] std::optional<Data::StarGift> LocalStarGiftBySlug(
	const QString &slug);

} // namespace Info::Profile::LocalMods
