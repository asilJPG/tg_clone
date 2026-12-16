#include "info/profile/info_profile_local_mods_box.h"

#include "info/profile/info_profile_local_mods.h"
#include "info/profile/info_profile_local_mods_editor.h"

#include "base/unixtime.h"
#include "boxes/peer_list_box.h"
#include "boxes/peer_list_controllers.h"
#include "boxes/star_gift_preview_box.h"
#include "data/data_session.h"
#include "data/data_thread.h"
#include "history/history.h"
#include "history/history_item.h"
#include "lang/lang_keys.h"
#include "ui/vertical_list.h"
#include "core/application.h"
#include "data/components/gift_auctions.h"
#include "data/data_document.h"
#include "data/data_star_gift.h"
#include "data/data_user.h"
#include "info/peer_gifts/info_peer_gifts_common.h"
#include "main/main_session.h"
#include "ui/layers/generic_box.h"
#include "ui/rp_widget.h"
#include "ui/widgets/buttons.h"
#include "ui/widgets/checkbox.h"
#include "ui/widgets/fields/input_field.h"
#include "ui/widgets/labels.h"
#include "ui/wrap/vertical_layout.h"
#include "window/window_controller.h"
#include "window/window_session_controller.h"
#include "styles/style_layers.h"
#include "styles/style_widgets.h"

#include <QtCore/QDateTime>
#include <map>
#include <QtCore/QRandomGenerator>

namespace Info::Profile::LocalMods {
namespace {

std::map<QString, std::shared_ptr<Data::UniqueGift>> &LocalUniques() {
	static auto result = std::map<QString, std::shared_ptr<Data::UniqueGift>>();
	return result;
}

std::map<uint64, Data::StarGift> &LocalGifts() {
	static auto result = std::map<uint64, Data::StarGift>();
	return result;
}

bool PostLocalGift(not_null<PeerData*> peer, const Data::StarGift &info) {
	static auto counter = uint64(0);
	auto stored = info;
	stored.id = (uint64(1) << 62) + 1000 + (++counter);
	stored.unique = nullptr;
	LocalGifts().emplace(stored.id, stored);

	const auto history = peer->owner().history(peer);
	auto &session = peer->session();
	const auto gift = MTP_starGift(
		MTP_flags(MTPDstarGift::Flags()),
		MTP_long(stored.id),
		MTP_documentEmpty(MTP_long(0)),
		MTP_long(stored.stars),
		MTPint(),
		MTPint(),
		MTPlong(),
		MTP_long(stored.starsConverted),
		MTPint(),
		MTPint(),
		MTPlong(),
		MTPlong(),
		MTPstring(),
		MTPPeer(),
		MTPint(),
		MTPint(),
		MTPint(),
		MTPstring(),
		MTPint(),
		MTPint(),
		MTPint(),
		MTPStarGiftBackground());
	using Flag = MTPDmessageService::Flag;
	const auto message = MTP_messageService(
		MTP_flags(Flag::f_out | Flag::f_from_id),
		MTP_int(0),
		peerToMTP(session.userPeerId()),
		peerToMTP(peer->id),
		MTPPeer(),
		MTPMessageReplyHeader(),
		MTP_int(base::unixtime::now()),
		MTP_messageActionStarGift(
			MTP_flags(MTPDmessageActionStarGift::Flags()),
			gift,
			MTPTextWithEntities(),
			MTPlong(),
			MTPint(),
			MTPlong(),
			MTPPeer(),
			MTPPeer(),
			MTPlong(),
			MTPstring(),
			MTPint(),
			MTPPeer(),
			MTPint()),
		MTPMessageReactions(),
		MTPint());
	const auto item = history->makeMessage(
		session.data().nextLocalMessageId(),
		message.c_messageService(),
		MessageFlag::Local);
	history->addNewLocalMessage(item);
	return true;
}

bool PostLocalTransfer(
		not_null<PeerData*> peer,
		const std::shared_ptr<Data::UniqueGift> &source) {
	auto list = Nfts();
	const auto i = std::find_if(begin(list), end(list), [&](const Nft &nft) {
		return nft.number == source->number
			&& nft.modelId == Data::IdFor(source->model).value;
	});
	if (i == end(list)) {
		return false;
	}
	list.erase(i);
	SaveNfts(list);

	auto unique = std::make_shared<Data::UniqueGift>(*source);
	unique->ownerId = peer->id;
	static auto counter = 0;
	const auto slug = QString::fromUtf8("localmod:")
		+ QString::number(++counter);
	LocalUniques()[slug] = unique;

	const auto history = peer->owner().history(peer);
	auto &session = peer->session();
	const auto gift = MTP_starGiftUnique(
		MTP_flags(MTPDstarGiftUnique::Flags()),
		MTPlong(),
		MTPint(),
		MTP_long(unique->initialGiftId),
		MTP_long(unique->initialGiftId),
		MTP_string(unique->title),
		MTP_string(slug),
		MTP_int(unique->number),
		MTPPeer(),
		MTPstring(),
		MTPstring(),
		MTP_vector<MTPStarGiftAttribute>(),
		MTP_int(0),
		MTP_int(0),
		MTPstring(),
		MTPVector<MTPStarsAmount>(),
		MTPPeer(),
		MTPlong(),
		MTPstring(),
		MTPlong(),
		MTPPeer(),
		MTPPeerColor(),
		MTPPeer(),
		MTPint(),
		MTPint());
	using Flag = MTPDmessageService::Flag;
	using ActionFlag = MTPDmessageActionStarGiftUnique::Flag;
	const auto message = MTP_messageService(
		MTP_flags(Flag::f_out | Flag::f_from_id),
		MTP_int(0),
		peerToMTP(session.userPeerId()),
		peerToMTP(peer->id),
		MTPPeer(),
		MTPMessageReplyHeader(),
		MTP_int(base::unixtime::now()),
		MTP_messageActionStarGiftUnique(
			MTP_flags(ActionFlag::f_transferred),
			gift,
			MTPint(),
			MTPlong(),
			MTPPeer(),
			MTPPeer(),
			MTPlong(),
			MTPStarsAmount(),
			MTPint(),
			MTPint(),
			MTPlong(),
			MTPint(),
			MTPTextWithEntities()),
		MTPMessageReactions(),
		MTPint());
	const auto item = history->makeMessage(
		session.data().nextLocalMessageId(),
		message.c_messageService(),
		MessageFlag::Local);
	history->addNewLocalMessage(item);
	return true;
}

void PickGiftBox(
		not_null<Ui::GenericBox*> box,
		not_null<Main::Session*> session,
		Fn<void(const Data::StarGift &)> picked) {
	box->setTitle(rpl::single(QString::fromUtf8("Выбери подарок")));
	box->setWidth(st::boxWideWidth);
	box->addButton(tr::lng_close(), [=] { box->closeBox(); });

	auto grid = object_ptr<Ui::RpWidget>(box);
	const auto raw = grid.data();
	struct State {
		std::vector<Data::StarGift> infos;
		std::vector<std::unique_ptr<Info::PeerGifts::GiftButton>> buttons;
	};
	const auto state = raw->lifetime().make_state<State>();
	const auto delegate = raw->lifetime().make_state<
		Info::PeerGifts::Delegate>(
			session,
			Info::PeerGifts::GiftButtonMode::Minimal);
	constexpr auto kColumns = 3;
	constexpr auto kGap = 8;
	const auto relayout = [=] {
		const auto width = raw->width();
		if (width <= 0) {
			return;
		}
		const auto cell = (width - (kColumns - 1) * kGap) / kColumns;
		for (auto i = 0; i != int(state->buttons.size()); ++i) {
			state->buttons[i]->setGeometry(
				QRect(
					(i % kColumns) * (cell + kGap),
					(i / kColumns) * (cell + kGap),
					cell,
					cell),
				delegate->buttonExtend());
		}
		const auto rows = (int(state->buttons.size()) + kColumns - 1)
			/ kColumns;
		raw->resize(width, rows * (cell + kGap));
	};
	Info::PeerGifts::GiftsStars(
		session,
		session->user()
	) | rpl::on_next([=](
			const std::vector<Info::PeerGifts::GiftTypeStars> &list) {
		state->buttons.clear();
		state->infos.clear();
		for (const auto &entry : list) {
			if (entry.resale || !entry.info.upgradable) {
				continue;
			}
			state->infos.push_back(entry.info);
		}
		for (auto i = 0; i != int(state->infos.size()); ++i) {
			auto button = std::make_unique<Info::PeerGifts::GiftButton>(
				raw,
				delegate);
			button->setDescriptor(
				Info::PeerGifts::GiftDescriptor(
					Info::PeerGifts::GiftTypeStars{
						.info = state->infos[i],
					}),
				Info::PeerGifts::GiftButtonMode::Minimal);
			const auto info = state->infos[i];
			button->setClickedCallback([=] {
				picked(info);
				box->closeBox();
			});
			button->show();
			state->buttons.push_back(std::move(button));
		}
		relayout();
	}, raw->lifetime());
	raw->widthValue() | rpl::on_next(relayout, raw->lifetime());
	box->addRow(std::move(grid));
}

void AskNumberBox(
		not_null<Ui::GenericBox*> box,
		Fn<void(int)> done) {
	box->setTitle(rpl::single(QString::fromUtf8("Номер подарка")));
	const auto field = box->addRow(object_ptr<Ui::InputField>(
		box,
		st::defaultInputField,
		rpl::single(QString::fromUtf8("Например, 157957")),
		QString::number(
			int(QRandomGenerator::global()->bounded(1000, 200000)))));
	const auto submit = [=] {
		const auto number = field->getLastText().trimmed().toInt();
		if (number <= 0) {
			field->showError();
			return;
		}
		done(number);
		box->closeBox();
	};
	field->submits() | rpl::on_next(submit, box->lifetime());
	box->addButton(rpl::single(QString::fromUtf8("Добавить")), submit);
	box->addButton(tr::lng_cancel(), [=] { box->closeBox(); });
}

void AskCountBox(
		not_null<Ui::GenericBox*> box,
		Fn<void(int)> done) {
	box->setTitle(rpl::single(QString::fromUtf8("Сколько NFT выдать")));
	const auto field = box->addRow(object_ptr<Ui::InputField>(
		box,
		st::defaultInputField,
		rpl::single(QString::fromUtf8("От 1 до 60")),
		QString::number(10)));
	const auto submit = [=] {
		const auto count = field->getLastText().trimmed().toInt();
		if (count <= 0 || count > 60) {
			field->showError();
			return;
		}
		done(count);
		box->closeBox();
	};
	field->submits() | rpl::on_next(submit, box->lifetime());
	box->addButton(rpl::single(QString::fromUtf8("Выдать")), submit);
	box->addButton(tr::lng_cancel(), [=] { box->closeBox(); });
}

void StartAddNft(
		not_null<Window::SessionController*> controller,
		Fn<void()> refresh,
		bool bulk) {
	const auto session = &controller->session();
	controller->show(Box(PickGiftBox, session, [=](
			const Data::StarGift &gift) {
		const auto giftId = gift.id;
		const auto auctions = &session->giftAuctions();
		const auto proceed = [=] {
			const auto lists = auctions->attributes(giftId);
			if (!lists
				|| lists->models.empty()
				|| lists->patterns.empty()
				|| lists->backdrops.empty()) {
				controller->showToast(
					QString::fromUtf8("Для этого подарка нет вариантов NFT"));
				return;
			}
			const auto attributes = *lists;
			if (bulk) {
				controller->show(Box(AskCountBox, [=](int count) {
					auto list = Nfts();
					auto &random = *QRandomGenerator::global();
					for (auto i = 0; i != count; ++i) {
						const auto &model = attributes.models[
							random.bounded(int(attributes.models.size()))];
						const auto &pattern = attributes.patterns[
							random.bounded(int(attributes.patterns.size()))];
						const auto &backdrop = attributes.backdrops[
							random.bounded(int(attributes.backdrops.size()))];
						const auto number = int(random.bounded(1000, 400000));
						list.push_back({
							.giftId = giftId,
							.modelId = Data::IdFor(model).value,
							.patternId = Data::IdFor(pattern).value,
							.backdropId = Data::IdFor(backdrop).value,
							.number = number,
							.label = model.name
								+ QString::fromUtf8(" · #")
								+ QString::number(number),
						});
					}
					SaveNfts(list);
					refresh();
				}));
				return;
			}
			controller->show(Box([=](not_null<Ui::GenericBox*> preview) {
				Ui::StarGiftPreviewPickBox(
					preview,
					QString::fromUtf8("NFT"),
					attributes,
					Data::GiftAttributeIdType::Model,
					std::shared_ptr<Data::UniqueGift>(),
					Fn<void(const Data::UniqueGift &)>([=](
							const Data::UniqueGift &chosen) {
					controller->show(Box(AskNumberBox, [=](int number) {
						auto list = Nfts();
						list.push_back({
							.giftId = giftId,
							.modelId = Data::IdFor(chosen.model).value,
							.patternId = Data::IdFor(chosen.pattern).value,
							.backdropId = Data::IdFor(chosen.backdrop).value,
							.number = number,
							.label = chosen.model.name
								+ QString::fromUtf8(" · #")
								+ QString::number(number),
						});
						SaveNfts(list);
						refresh();
					}));
					}));
			}));
		};
		if (auctions->attributes(giftId)) {
			proceed();
		} else {
			auctions->requestAttributes(giftId, proceed);
		}
	}));
}

void ModsBox(
		not_null<Ui::GenericBox*> box,
		not_null<Window::SessionController*> controller) {
	box->setTitle(rpl::single(QString::fromUtf8("Локальные моды")));
	box->setWidth(st::boxWideWidth);

	auto stored = QSettings(Path(), QSettings::IniFormat);
	const auto enabled = box->addRow(object_ptr<Ui::Checkbox>(
		box,
		QString::fromUtf8("Включить моды"),
		Enabled()));
	box->addSkip(st::defaultVerticalListSkip);

	const auto toggle = [&](const QString &text, const QString &key) {
		const auto result = box->addRow(object_ptr<Ui::Checkbox>(
			box,
			text,
			stored.value(key, false).toBool()));
		box->addSkip(st::defaultVerticalListSkip);
		return result;
	};
	const auto ghost = toggle(
		QString::fromUtf8("Ghost mode: без онлайна, прочтений и просмотров"),
		u"mods/ghost"_q);
	const auto hideTyping = toggle(
		QString::fromUtf8("Скрывать «печатает»"),
		u"mods/hide_typing"_q);
	const auto saveDeleted = toggle(
		QString::fromUtf8("Сохранять удалённые сообщения"),
		u"mods/save_deleted"_q);
	const auto editHistory = toggle(
		QString::fromUtf8("Показывать прежние версии изменённых сообщений"),
		u"mods/edit_history"_q);

	const auto field = [&](const QString &placeholder, const QString &value) {
		return box->addRow(object_ptr<Ui::InputField>(
			box,
			st::defaultInputField,
			rpl::single(placeholder),
			value));
	};
	const auto username = field(
		QString::fromUtf8("Username (пусто — настоящий)"),
		stored.value(u"profile/username"_q).toString());
	const auto phone = field(
		QString::fromUtf8("Номер (пусто — настоящий)"),
		stored.value(u"profile/phone"_q).toString());
	const auto stars = field(
		QString::fromUtf8("Баланс Stars (пусто — настоящий)"),
		stored.value(u"profile/stars"_q).toString());

	box->addSkip(st::defaultVerticalListSkip);
	box->addRow(object_ptr<Ui::FlatLabel>(
		box,
		QString::fromUtf8("Мои NFT"),
		st::defaultFlatLabel));
	const auto list = box->addRow(object_ptr<Ui::VerticalLayout>(box));
	const auto refresh = std::make_shared<Fn<void()>>();
	*refresh = [=] {
		list->clear();
		auto nfts = Nfts();
		if (nfts.empty()) {
			list->add(object_ptr<Ui::FlatLabel>(
				list,
				QString::fromUtf8("Пока пусто. Нажми «Добавить NFT»."),
				st::defaultFlatLabel));
		}
		for (auto i = 0; i != int(nfts.size()); ++i) {
			const auto row = list->add(object_ptr<Ui::VerticalLayout>(list));
			row->add(object_ptr<Ui::FlatLabel>(
				row,
				nfts[i].label,
				st::defaultFlatLabel));
			const auto remove = row->add(object_ptr<Ui::RoundButton>(
				row,
				rpl::single(QString::fromUtf8("Удалить")),
				st::defaultLightButton));
			remove->setClickedCallback([=] {
				auto all = Nfts();
				if (i < int(all.size())) {
					all.erase(begin(all) + i);
					SaveNfts(all);
				}
				(*refresh)();
			});
			Ui::AddSkip(row);
		}
		list->resizeToWidth(list->width());
	};
	(*refresh)();

	const auto add = box->addRow(object_ptr<Ui::RoundButton>(
		box,
		rpl::single(QString::fromUtf8("Добавить NFT")),
		st::defaultActiveButton));
	add->setClickedCallback([=] {
		StartAddNft(controller, [=] { (*refresh)(); }, false);
	});
	const auto bulk = box->addRow(object_ptr<Ui::RoundButton>(
		box,
		rpl::single(QString::fromUtf8("Выдать пачкой (случайные)")),
		st::defaultLightButton));
	bulk->setClickedCallback([=] {
		StartAddNft(controller, [=] { (*refresh)(); }, true);
	});
	const auto extra = box->addRow(object_ptr<Ui::RoundButton>(
		box,
		rpl::single(QString::fromUtf8(
			"Обычные подарки, транзакции (старое окно)")),
		st::defaultLightButton));
	extra->setClickedCallback([=] {
		ShowEditor(box);
	});

	box->addButton(rpl::single(QString::fromUtf8("Сохранить")), [=] {
		const auto amount = stars->getLastText().trimmed();
		auto valid = false;
		const auto count = amount.toLongLong(&valid);
		if (!amount.isEmpty()
			&& (!valid || count < 0 || count > 1'000'000'000'000LL)) {
			stars->showError();
			return;
		}
		auto nick = username->getLastText().trimmed();
		if (nick.startsWith('@')) {
			nick.remove(0, 1);
		}
		auto out = QSettings(Path(), QSettings::IniFormat);
		out.setValue(u"mods/enabled"_q, enabled->checked());
		out.setValue(u"mods/ghost"_q, ghost->checked());
		out.setValue(u"mods/hide_typing"_q, hideTyping->checked());
		out.setValue(u"mods/save_deleted"_q, saveDeleted->checked());
		out.setValue(u"mods/edit_history"_q, editHistory->checked());
		out.setValue(u"profile/username"_q, nick);
		out.setValue(u"profile/phone"_q, phone->getLastText().trimmed());
		out.setValue(u"profile/stars"_q, amount);
		out.sync();
		controller->showToast(QString::fromUtf8("Сохранено"));
		box->closeBox();
	});
	box->addButton(tr::lng_close(), [=] { box->closeBox(); });
}

} // namespace

bool IsLocalNft(const Data::UniqueGift &unique) {
	return (unique.id >> 61) == 1;
}

std::optional<Data::StarGift> LocalStarGiftBySlug(const QString &slug) {
	const auto &map = LocalUniques();
	const auto i = map.find(slug);
	if (i == end(map)) {
		return std::nullopt;
	}
	const auto &unique = i->second;
	return Data::StarGift{
		.id = unique->initialGiftId,
		.unique = unique,
		.document = unique->model.document,
	};
}

void ChooseRecipient(
		not_null<Window::SessionController*> window,
		Fn<bool(not_null<PeerData*>)> pick) {
	class Controller final : public ChooseRecipientBoxController {
	public:
		Controller(
			not_null<Window::SessionController*> window,
			Fn<bool(not_null<PeerData*>)> pick)
		: ChooseRecipientBoxController({
			.session = &window->session(),
			.callback = [=](not_null<Data::Thread*> thread) {
				const auto weak = base::make_weak(window);
				const auto peer = thread->peer();
				if (!pick(peer)) {
					window->showToast(QString::fromUtf8(
						"Не удалось передать"));
					return;
				}
				if (weak) {
					window->showPeerHistory(peer);
				}
				if (weak) {
					window->hideLayer(anim::type::normal);
				}
			},
			.filter = [=](not_null<Data::Thread*> thread) {
				return thread->peer()->isUser();
			},
		}) {
		}

	private:
		void prepareViewHook() override {
			ChooseRecipientBoxController::prepareViewHook();
			delegate()->peerListSetTitle(
				rpl::single(QString::fromUtf8("Кому передать")));
		}

	};

	window->show(
		Box<PeerListBox>(
			std::make_unique<Controller>(window, std::move(pick)),
			[](not_null<PeerListBox*> box) {
				box->addButton(tr::lng_cancel(), [=] {
					box->closeBox();
				});
			}));
}

void ShowLocalTransfer(
		not_null<Window::SessionController*> window,
		std::shared_ptr<Data::UniqueGift> unique) {
	ChooseRecipient(window, [=](not_null<PeerData*> peer) {
		return PostLocalTransfer(peer, unique);
	});
}

void ShowLocalGiftTransfer(
		not_null<Window::SessionController*> window,
		const Data::StarGift &info,
		int line) {
	ChooseRecipient(window, [=](not_null<PeerData*> peer) {
		if (!PostLocalGift(peer, info)) {
			return false;
		}
		DecrementGiftLine(line);
		return true;
	});
}

std::optional<Data::StarGift> LocalStarGiftById(uint64 id) {
	const auto &map = LocalGifts();
	const auto i = map.find(id);
	return (i != end(map))
		? std::make_optional(i->second)
		: std::nullopt;
}

void ShowLocalModsBox() {
	const auto window = Core::App().activePrimaryWindow();
	const auto controller = window ? window->sessionController() : nullptr;
	if (!controller) {
		return;
	}
	controller->show(Box(ModsBox, controller));
}

} // namespace Info::Profile::LocalMods
