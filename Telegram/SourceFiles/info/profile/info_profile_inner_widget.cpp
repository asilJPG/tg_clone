/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "info/profile/info_profile_inner_widget.h"

#include <QtGui/QFont>
#include <QtGui/QLinearGradient>
#include <QtGui/QPainter>
#include "info/profile/info_profile_local_mods.h"
#include "ui/rp_widget.h"
#include "info/peer_gifts/info_peer_gifts_common.h"
#include "data/data_star_gift.h"
#include "data/data_document.h"

#include "api/api_peer_photo.h"
#include "apiwrap.h"
#include "data/data_changes.h"
#include "data/data_channel.h"
#include "data/data_file_origin.h"
#include "data/data_forum_topic.h"
#include "data/data_peer.h"
#include "data/data_photo.h"
#include "data/data_saved_sublist.h"
#include "data/data_user.h"
#include "info/profile/tabs/adapters/info_profile_tab_chats.h"
#include "info/profile/tabs/adapters/info_profile_tab_media.h"
#include "info/profile/tabs/adapters/info_profile_tab_members.h"
#include "info/profile/tabs/adapters/info_profile_tab_peer_lists.h"
#include "info/profile/tabs/adapters/info_profile_tab_polls.h"
#include "info/profile/tabs/adapters/info_profile_tab_saved.h"
#include "info/profile/tabs/adapters/info_profile_tab_stories.h"
#include "info/profile/tabs/info_profile_tabs_host.h"
#include "info/profile/info_profile_actions.h"
#include "info/profile/info_profile_bot_media_previews.h"
#include "info/profile/info_profile_icon.h"
#include "info/profile/info_profile_members.h"
#include "info/profile/info_profile_shared_media_classic.h"
#include "info/profile/info_profile_top_bar.h"
#include "info/profile/info_profile_values.h"
#include "info/profile/info_profile_widget.h"
#include "info/saved/info_saved_music_widget.h"
#include "info/info_controller.h"
#include "info/info_memento.h"
#include "info/info_wrap_widget.h"
#include "info_profile_actions.h"
#include "lang/lang_keys.h"
#include "main/main_session.h"
#include "ui/text/custom_emoji_helper.h"
#include "ui/widgets/buttons.h"
#include "ui/widgets/checkbox.h"
#include "ui/widgets/labels.h"
#include "ui/widgets/scroll_area.h"
#include "ui/widgets/shadow.h"
#include "ui/wrap/fade_wrap.h"
#include "ui/wrap/slide_wrap.h"
#include "ui/wrap/vertical_layout.h"
#include "ui/new_badges.h"
#include "ui/painter.h"
#include "ui/ui_utility.h"
#include "ui/vertical_list.h"

#include "styles/style_info.h"

namespace Info {
namespace Profile {

namespace {

constexpr auto kMembersInlineMax = 5;

[[nodiscard]] rpl::producer<bool> MembersInTabValue(not_null<PeerData*> peer) {
	const auto channel = peer->asChannel();
	return MembersCountValue(
		peer
	) | rpl::filter([=](int count) {
		return (count > 0) && (!channel || channel->membersCountKnown());
	}) | rpl::map([](int count) {
		return (count > kMembersInlineMax);
	}) | rpl::take(1);
}

} // namespace

void AddUnofficialSecurityRiskWarning(
		not_null<Ui::VerticalLayout*> layout,
		not_null<UserData*> user) {
	const auto wrap = layout->add(
		object_ptr<Ui::SlideWrap<Ui::VerticalLayout>>(
			layout,
			object_ptr<Ui::VerticalLayout>(layout)));
	const auto content = wrap->entity();
	user->session().changes().peerFlagsValue(
		user,
		Data::PeerUpdate::Flag::FullInfo
	) | rpl::on_next([=] {
		while (content->count()) {
			delete content->widgetAt(0);
		}
		const auto risk = user->unofficialSecurityRisk();
		if (risk) {
			auto helper = Ui::Text::CustomEmojiHelper();
			auto icon = helper.paletteDependent(Ui::AttentionMarkEmoji());
			auto label = object_ptr<Ui::FlatLabel>(
				content,
				tr::lng_profile_unofficial_warning(
					lt_icon,
					rpl::single(std::move(icon)),
					lt_name,
					rpl::single(TextWithEntities{ user->firstName }),
					tr::marked),
				st::defaultDividerLabel.label,
				st::defaultPopupMenu,
				helper.context([=] { content->update(); }));
			content->add(object_ptr<Ui::DividerLabel>(
				content,
				std::move(label),
				st::defaultBoxDividerLabelPadding,
				st::defaultDividerLabel.bar,
				RectParts()));
		}
		content->resizeToWidth(content->width());
		wrap->toggle(risk, anim::type::instant);
	}, content->lifetime());
}

InnerWidget::InnerWidget(
	QWidget *parent,
	not_null<Controller*> controller,
	Origin origin)
: RpWidget(parent)
, _controller(controller)
, _peer(_controller->key().peer())
, _migrated(_controller->migrated())
, _topic(_controller->key().topic())
, _sublist(_controller->key().sublist())
, _savedMessages(_controller->key().savedMessages() != nullptr)
, _content(setupContent(this, origin)) {
	_content->heightValue(
	) | rpl::on_next([this](int height) {
		if (!_inResize) {
			resizeToWidth(width());
			updateDesiredHeight();
		}
	}, lifetime());
}

rpl::producer<> InnerWidget::backRequest() const {
	return _backClicks.events();
}

object_ptr<Ui::RpWidget> InnerWidget::setupContent(
		not_null<RpWidget*> parent,
		Origin origin) {
	if (const auto user = _peer->asUser()) {
		user->session().changes().peerFlagsValue(
			user,
			Data::PeerUpdate::Flag::FullInfo
		) | rpl::on_next([=] {
			const auto &photos = user->session().api().peerPhoto();
			if (const auto original = photos.nonPersonalPhoto(user)) {
				// Preload it for the edit contact box.
				_nonPersonalView = original->createMediaView();
				const auto id = peerToUser(user->id);
				original->load(Data::FileOriginFullUser{ id });
			}
		}, lifetime());
	}

	auto result = object_ptr<Ui::VerticalLayout>(parent);

	if (!_savedMessages) {
		if (const auto user = _peer->asUser()) {
			AddUnofficialSecurityRiskWarning(result.data(), user);
		}
	}

	const auto skip = st::infoProfileSkip;
	Ui::AddSkip(result.data(), skip);
	auto blocks = Ui::VerticalBlocks(result.data(), {
		.skip = skip,
		.duration = st::infoSlideDuration,
	});
	if (_topic && _topic->creating()) {
		Ui::AddSkip(result.data(), skip);
		return result;
	}

	if (!_savedMessages) {
		AddDetailsBlocks(
			blocks,
			_controller,
			_peer,
			_topic,
			_sublist,
			origin);
	}

	if (_peer->isSelf() && !_savedMessages && !_topic && !_sublist
		&& LocalMods::Enabled()) {
		const auto gifts = LocalMods::Gifts();
		if (!gifts.isEmpty()) {
			auto showcase = object_ptr<Ui::VerticalLayout>(result.data());
			showcase->add(object_ptr<Ui::FlatLabel>(
				showcase.data(),
				u"🎁 Мои подарки"_q,
				st::defaultFlatLabel));
			Ui::AddSkip(showcase.data(), skip);
			struct Item {
				QString emoji;
				QString name;
				QString count;
				int hue = 0;
			};
			auto parsed = std::make_shared<std::vector<Item>>();
			for (const auto &gift : gifts) {
				auto item = Item();
				const auto space = gift.indexOf(' ');
				item.emoji = (space > 0) ? gift.left(space) : gift;
				auto rest = (space > 0) ? gift.mid(space + 1) : QString();
				const auto times = rest.lastIndexOf(QChar(0xD7));
				if (times > 0) {
					item.count = rest.mid(times);
					rest = rest.left(times).trimmed();
				}
				item.name = rest;
				item.hue = int(qHash(item.name) % 360);
				parsed->push_back(std::move(item));
			}
			auto grid = object_ptr<Ui::RpWidget>(showcase.data());
			const auto raw = grid.data();
			constexpr auto kColumns = 3;
			constexpr auto kGap = 8;
			const auto cellSize = [=](int width) {
				return (width - (kColumns - 1) * kGap) / kColumns;
			};
			struct RealState {
				std::vector<std::unique_ptr<Info::PeerGifts::GiftButton>>
					buttons;
				std::vector<bool> real;
			};
			const auto session = &_peer->session();
			const auto delegate = raw->lifetime().make_state<
				Info::PeerGifts::Delegate>(
					session,
					Info::PeerGifts::GiftButtonMode::Minimal);
			const auto real = raw->lifetime().make_state<RealState>();
			real->real.assign(parsed->size(), false);
			const auto place = [=] {
				const auto cell = cellSize(raw->width());
				for (auto i = 0; i != int(parsed->size()); ++i) {
					if (!real->real[i] || !real->buttons[i]) {
						continue;
					}
					const auto x = (i % kColumns) * (cell + kGap);
					const auto y = (i / kColumns) * (cell + kGap);
					real->buttons[i]->setGeometry(
						QRect(x, y, cell, cell),
						delegate->buttonExtend());
				}
			};
			Info::PeerGifts::GiftsStars(
				session,
				_peer
			) | rpl::on_next([=](
					const std::vector<Info::PeerGifts::GiftTypeStars> &list) {
				real->buttons.clear();
				real->buttons.resize(parsed->size());
				real->real.assign(parsed->size(), false);
				for (auto i = 0; i != int(parsed->size()); ++i) {
					const auto &emoji = (*parsed)[i].emoji;
					for (const auto &entry : list) {
						if (entry.resale) {
							continue;
						}
						const auto sticker = entry.info.document->sticker();
						if (!sticker || sticker->alt.isEmpty()) {
							continue;
						}
						if (!sticker->alt.startsWith(emoji)
							&& !emoji.startsWith(sticker->alt)) {
							continue;
						}
						auto button = std::make_unique<
							Info::PeerGifts::GiftButton>(raw, delegate);
						button->setDescriptor(
							Info::PeerGifts::GiftDescriptor(
								Info::PeerGifts::GiftTypeStars{
									.info = entry.info,
								}),
							Info::PeerGifts::GiftButtonMode::Minimal);
						button->show();
						real->buttons[i] = std::move(button);
						real->real[i] = true;
						break;
					}
				}
				place();
				raw->update();
			}, raw->lifetime());
			raw->widthValue(
			) | rpl::on_next([=](int width) {
				const auto rows = (int(parsed->size()) + kColumns - 1)
					/ kColumns;
				const auto cell = cellSize(width);
				raw->resize(
					width,
					rows * (cell + kGap) - (rows ? kGap : 0));
				place();
			}, raw->lifetime());
			raw->paintRequest(
			) | rpl::on_next([=] {
				auto p = QPainter(raw);
				p.setRenderHint(QPainter::Antialiasing);
				const auto cell = cellSize(raw->width());
				auto emojiFont = QFont();
				emojiFont.setPixelSize(std::max(cell / 3, 18));
				auto nameFont = QFont();
				nameFont.setPixelSize(12);
				nameFont.setBold(true);
				for (auto i = 0; i != int(parsed->size()); ++i) {
					const auto &item = (*parsed)[i];
					const auto x = (i % kColumns) * (cell + kGap);
					const auto y = (i / kColumns) * (cell + kGap);
					if (real->real[i]) {
						continue;
					}
					const auto rect = QRect(x, y, cell, cell);
					auto gradient = QLinearGradient(
						rect.topLeft(),
						rect.bottomRight());
					gradient.setColorAt(
						0.,
						QColor::fromHsv(item.hue, 130, 175));
					gradient.setColorAt(
						1.,
						QColor::fromHsv((item.hue + 35) % 360, 150, 100));
					p.setPen(Qt::NoPen);
					p.setBrush(gradient);
					p.drawRoundedRect(rect, 14, 14);
					p.setPen(Qt::white);
					p.setFont(emojiFont);
					p.drawText(
						rect.adjusted(0, 6, 0, -(cell / 4)),
						Qt::AlignCenter,
						item.emoji);
					p.setFont(nameFont);
					const auto label = p.fontMetrics().elidedText(
						item.name,
						Qt::ElideRight,
						cell - 12);
					p.drawText(
						rect.adjusted(6, 0, -6, -8),
						Qt::AlignHCenter | Qt::AlignBottom,
						label);
					if (!item.count.isEmpty()) {
						const auto badge = QRect(
							x + cell - 40,
							y + 6,
							34,
							18);
						p.setPen(Qt::NoPen);
						p.setBrush(QColor(0, 0, 0, 120));
						p.drawRoundedRect(badge, 9, 9);
						p.setPen(Qt::white);
						p.setFont(nameFont);
						p.drawText(badge, Qt::AlignCenter, item.count);
					}
				}
			}, raw->lifetime());
			showcase->add(std::move(grid));
			blocks.add(std::move(showcase), rpl::single(true));
		}
	}

	const auto thirdColumn = (_controller->wrap() == Wrap::Side);
	const auto bot = (_topic || _sublist) ? nullptr : _peer->asBot();
	const auto tabs = UseProfileMediaTabs() && !thirdColumn;
	auto sharedTracker = Ui::MultiSlideTracker();
	if (!tabs) {
		auto sharedMediaWidget = SetupSharedMediaClassic(
			result.data(),
			_controller,
			_peer,
			_topic,
			_sublist,
			_migrated,
			sharedTracker);
		const auto raw = sharedMediaWidget.data();
		_sharedMediaWrap = raw;
		blocks.addSeparator();
		blocks.add(std::move(sharedMediaWidget));
	}

	const auto appendSharedTabs = [&](auto &tabs) {
		using namespace rpl::mappers;
		const auto tabsPeer = _sublist ? _sublist->sublistPeer() : _peer;
		const auto topicRootId = _topic ? _topic->rootId() : MsgId();
		const auto monoforumPeerId = _sublist
			? _sublist->sublistPeer()->id
			: PeerId();
		const auto countValue = [&](Storage::SharedMediaType type) {
			return SharedMediaCountValue(
				_peer,
				topicRootId,
				monoforumPeerId,
				_migrated,
				type);
		};
		const auto addTab = [&](Storage::SharedMediaType type) {
			tabs.push_back(MakeMediaTabDescriptor(
				type,
				countValue(type) | rpl::map(_1 > 0)));
		};
		const auto addMediaTabs = [&] {
			using Type = Storage::SharedMediaType;
			tabs.push_back(MakeMediaTabDescriptor(
				Type::PhotoVideo,
				rpl::combine(
					MediaTabsExpandedValue(),
					countValue(Type::Photo),
					countValue(Type::Video)
				) | rpl::map([](bool expanded, int photos, int videos) {
					return !expanded && (photos + videos > 0);
				})));
			const auto addSplit = [&](Type type) {
				tabs.push_back(MakeMediaTabDescriptor(
					type,
					rpl::combine(
						MediaTabsExpandedValue(),
						countValue(type)
					) | rpl::map([](bool expanded, int count) {
						return expanded && (count > 0);
					})));
			};
			addSplit(Type::Photo);
			addSplit(Type::Video);
		};
		if (_savedMessages) {
			tabs.push_back(MakeChatsTabDescriptor());
		}
		if (!_topic && !_savedMessages) {
			tabs.push_back(MakeStoriesTabDescriptor(tabsPeer));
		}
		if (!_topic && !_savedMessages && !_sublist) {
			tabs.push_back(MakeGiftsTabDescriptor(_peer));
		}
		if ((_peer->isChat() || _peer->isMegagroup())
			&& !_peer->isMonoforum()
			&& !_topic
			&& !_sublist) {
			tabs.push_back(MakeMembersTabDescriptor(
				_peer,
				MembersInTabValue(_peer)));
		}
		addMediaTabs();
		if (!_topic && !_savedMessages) {
			tabs.push_back(MakeSavedTabDescriptor(tabsPeer));
		}
		addTab(Storage::SharedMediaType::File);
		addTab(Storage::SharedMediaType::Link);
		addTab(Storage::SharedMediaType::MusicFile);
		tabs.push_back(MakePollsTabDescriptor(
			countValue(Storage::SharedMediaType::Poll) | rpl::map(_1 > 0)));
		addTab(Storage::SharedMediaType::RoundVoiceFile);
		addTab(Storage::SharedMediaType::GIF);
		if (!_topic && !_sublist && !_savedMessages) {
			if (const auto user = _peer->asUser()) {
				tabs.push_back(MakeCommonGroupsTabDescriptor(user));
			}
			if (_peer->asBot() || _peer->asBroadcast()) {
				tabs.push_back(MakeSimilarPeersTabDescriptor(_peer));
			}
		}
	};
	const auto addTabsHost = [&] {
		auto descriptors = std::vector<MediaTabDescriptor>();
		if (bot) {
			descriptors.push_back(MakeBotMediaPreviewsTab(bot));
		}
		if (tabs) {
			appendSharedTabs(descriptors);
		}
		auto tabsHost = object_ptr<TabsHost>(
			result.data(),
			TabsHost::Descriptor{
				.context = MediaTabContext{
					.controller = _controller,
					.peer = _peer,
					.topic = _topic,
					.sublist = _sublist,
					.migrated = _migrated,
					.onlineCountChanged = [this](int count) {
						_onlineCount.fire_copy(count);
					},
				},
				.tabs = std::move(descriptors),
			});
		const auto raw = tabsHost.data();
		_tabsHost = raw;
		raw->scrollToRequests(
		) | rpl::on_next([this, raw](Ui::ScrollToRequest request) {
			const auto shift = MapFrom(this, raw, QPoint()).y();
			_scrollToRequests.fire({
				request.ymin + shift,
				(request.ymax < 0) ? -1 : (request.ymax + shift),
			});
		}, raw->lifetime());
		blocks.addSeparator();
		blocks.add(std::move(tabsHost));
	};
	if (_topic || _sublist || _savedMessages) {
		if (tabs) {
			addTabsHost();
			if (_savedMessages) {
				// The bar is pinned at its minimum height there, so the
				// tabs behave as docked from the very start.
				_tabsDocked = true;
			}
		}
		Ui::AddSkip(result.data(), skip);
		return result;
	}
	blocks.addSeparator();
	blocks.add(SetupChannelMembersAndManage(
		_controller,
		result.data(),
		_peer));
	blocks.addSeparator();
	AddActionsBlocks(blocks, _controller, _peer);
	if ((_peer->isChat() || _peer->isMegagroup())
		&& !_peer->isMonoforum()) {
		auto shown = [&]() -> rpl::producer<bool> {
			if (!tabs) {
				return rpl::single(true);
			}
			return MembersInTabValue(_peer) | rpl::map([](bool inTab) {
				return !inTab;
			});
		}();
		blocks.addSeparator();
		blocks.add(makeMembersPart(result.data(), std::move(shown)));
	}
	if (tabs || bot) {
		addTabsHost();
	}
	Ui::AddSkip(result.data(), skip);
	return result;
}

Ui::VerticalBlocks::Part InnerWidget::makeMembersPart(
		not_null<QWidget*> parent,
		rpl::producer<bool> shown) {
	auto wrap = object_ptr<Ui::SlideWrap<Ui::VerticalLayout>>(
		parent,
		object_ptr<Ui::VerticalLayout>(parent));
	const auto raw = wrap.data();
	const auto inner = raw->entity();
	const auto toggled = raw->lifetime().make_state<rpl::variable<bool>>();
	raw->toggleOn(toggled->value(), anim::type::instant);

	using namespace rpl::mappers;
	std::move(
		shown
	) | rpl::filter(_1) | rpl::take(1) | rpl::on_next([=] {
		_members = inner->add(object_ptr<Members>(inner, _controller));
		_members->scrollToRequests(
		) | rpl::on_next([this](Ui::ScrollToRequest request) {
			auto min = (request.ymin < 0)
				? request.ymin
				: MapFrom(this, _members, QPoint(0, request.ymin)).y();
			auto max = (request.ymin < 0)
				? MapFrom(this, _members, QPoint()).y()
				: (request.ymax < 0)
				? request.ymax
				: MapFrom(this, _members, QPoint(0, request.ymax)).y();
			_scrollToRequests.fire({ min, max });
		}, _members->lifetime());
		_members->onlineCountValue(
		) | rpl::on_next([=](int count) {
			_onlineCount.fire_copy(count);
		}, _members->lifetime());
		_members->fullCountValue(
		) | rpl::on_next([=](int count) {
			*toggled = (count > 0);
		}, _members->lifetime());
	}, raw->lifetime());
	return {
		.widget = std::move(wrap),
		.shown = raw->toggledValue(),
	};
}

int InnerWidget::countDesiredHeight() const {
	return _content->height() + (_members
		? (_members->desiredHeight() - _members->height())
		: 0);
}

void InnerWidget::visibleTopBottomUpdated(
		int visibleTop,
		int visibleBottom) {
	setChildVisibleTopBottom(_content, visibleTop, visibleBottom);
	if (_tabsHost) {
		const auto top = MapFrom(this, _tabsHost, QPoint()).y();
		if (!_clampingTabsScroll && (top > 0) && _tabsHost->searching()) {
			const auto offDock = _tabsHost->searchContentFits()
				? (visibleTop != top)
				: (visibleTop < top);
			if (offDock) {
				_clampingTabsScroll = true;
				_scrollToRequests.fire({ top, -1 });
				_clampingTabsScroll = false;
				return;
			}
		}
		_tabsHost->setVisibleRegion(visibleTop - top, visibleBottom - top);
		_tabsDocked = _savedMessages
			|| ((top > 0) && (visibleTop >= top));
	}
}

void InnerWidget::saveState(not_null<Memento*> memento) {
	if (_members) {
		memento->setMembersState(_members->saveState());
	}
	if (_tabsHost) {
		memento->setTabsState(_tabsHost->saveState());
	}
}

void InnerWidget::restoreState(not_null<Memento*> memento) {
	if (_members) {
		_members->restoreState(memento->membersState());
	}
	if (_sharedMediaWrap) {
		_sharedMediaWrap->finishAnimating();
	}
	if (_tabsHost) {
		_tabsHost->restoreState(memento->tabsState());
	}
}

rpl::producer<Ui::ScrollToRequest> InnerWidget::scrollToRequests() const {
	return _scrollToRequests.events();
}

rpl::producer<int> InnerWidget::desiredHeightValue() const {
	return _desiredHeight.value();
}

int InnerWidget::resizeGetHeight(int newWidth) {
	_inResize = true;
	auto guard = gsl::finally([&] { _inResize = false; });

	_content->resizeToWidth(newWidth);
	_content->moveToLeft(0, 0);
	updateDesiredHeight();
	return _content->heightNoMargins();
}

void InnerWidget::enableBackButton() {
	_backToggles.force_assign(true);
}

void InnerWidget::showFinished() {
	_showFinished.fire({});
}

void InnerWidget::checkBeforeCloseByEscape(Fn<void()> close) {
	if (const auto top = _topBar.get()) {
		top->checkBeforeCloseByEscape(std::move(close));
	} else {
		close();
	}
}

bool InnerWidget::searchAvailable() const {
	const auto top = _topBar.get();
	return top && top->searchAvailable();
}

void InnerWidget::showSearch() {
	if (const auto top = _topBar.get()) {
		top->showSearch();
	}
}

bool InnerWidget::hasFlexibleTopBar() const {
	return true;
}

base::weak_qptr<Ui::RpWidget> InnerWidget::createPinnedToTop(
		not_null<Ui::RpWidget*> parent) {
	const auto shown = _sublist ? _sublist->sublistPeer().get() : _peer.get();
	const auto content = Ui::CreateChild<TopBar>(
		parent,
		TopBar::Descriptor{
			.controller = _controller->parentController(),
			.key = _controller->key(),
			.wrap = _controller->wrapValue(),
			.peer = _sublist ? shown : nullptr,
			.backToggles = _backToggles.value(),
			.showFinished = _showFinished.events(),
			.customStatus = (_savedMessages
				? SavedChatsCountStatus(&_peer->session())
				: rpl::producer<TextWithEntities>()),
			.showSavedMusic = [controller = _controller, shown] {
				controller->showSection(Info::Saved::MakeMusic(shown));
			},
		});
	content->backRequest(
	) | rpl::start_to_stream(_backClicks, content->lifetime());
	content->setOnlineCount(_onlineCount.events());
	if (_tabsHost) {
		content->bindActiveTab(
			_tabsHost->activeTabBindings(),
			_tabsDocked.value());
	} else if (_members
		&& UseProfileMediaTabs()
		&& (_controller->wrap() == Wrap::Side)) {
		const auto members = _members;
		content->setupStandaloneGroupControl(
			members->groupByRoleValue(),
			members->groupByRoleAvailableValue(),
			members->rowsVisibleValue(),
			crl::guard(members, [=](bool grouped) {
				members->setGroupByRole(grouped);
			}));
	}
	_topBar = content;
	return base::make_weak(not_null<Ui::RpWidget*>{ content });
}

base::weak_qptr<Ui::RpWidget> InnerWidget::createPinnedToBottom(
		not_null<Ui::RpWidget*> parent) {
	return nullptr;
}

} // namespace Profile
} // namespace Info
