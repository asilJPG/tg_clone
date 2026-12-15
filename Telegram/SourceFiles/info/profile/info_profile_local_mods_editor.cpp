#include "info/profile/info_profile_local_mods_editor.h"

#include "info/profile/info_profile_local_mods.h"

#include "base/unixtime.h"
#include "core/application.h"
#include "data/data_peer_id.h"
#include "data/data_session.h"
#include "history/history.h"
#include "history/history_item.h"
#include "main/main_session.h"
#include "window/window_controller.h"
#include "window/window_session_controller.h"

#include <QtCore/QDateTime>
#include <QtCore/QLocale>
#include <QtCore/QSettings>
#include <QtWidgets/QCheckBox>
#include <QtWidgets/QComboBox>
#include <QtWidgets/QDialog>
#include <QtWidgets/QDialogButtonBox>
#include <QtWidgets/QFormLayout>
#include <QtWidgets/QFrame>
#include <QtWidgets/QGridLayout>
#include <QtWidgets/QHBoxLayout>
#include <QtWidgets/QHeaderView>
#include <QtWidgets/QLabel>
#include <QtWidgets/QLineEdit>
#include <QtWidgets/QMessageBox>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QScrollArea>
#include <QtWidgets/QSpinBox>
#include <QtWidgets/QTabWidget>
#include <QtWidgets/QTableWidget>
#include <QtWidgets/QVBoxLayout>

#include <memory>
#include <vector>

namespace Info::Profile::LocalMods {
namespace {

struct Gift {
	QString emoji;
	QString name;
};

constexpr auto kMaxCount = 99;
constexpr auto kMaxStars = 1'000'000'000'000LL;

const auto kStyle = uR"(
QDialog { background: #15171b; }
QLabel { color: #e8eaed; font-size: 13px; }
QLabel#title { font-size: 20px; font-weight: 600; }
QLabel#hint { color: #8b929c; font-size: 12px; }
QCheckBox { color: #e8eaed; font-size: 14px; }
QLineEdit, QSpinBox, QComboBox {
	border: 1px solid #2d3139;
	border-radius: 12px;
	padding: 7px 12px;
	background: #1f2228;
	color: #e8eaed;
	font-size: 13px;
}
QLineEdit:focus, QSpinBox:focus { border-color: #2f8cff; }
QComboBox QAbstractItemView {
	background: #1f2228;
	color: #e8eaed;
	selection-background-color: #2f8cff;
}
QTableWidget {
	border: 1px solid #2d3139;
	border-radius: 12px;
	background: #1b1d22;
	color: #e8eaed;
	font-size: 14px;
	gridline-color: transparent;
}
QTableWidget::item { padding: 4px 8px; }
QHeaderView::section {
	background: #1b1d22;
	color: #8b929c;
	border: none;
	padding: 6px;
}
QTabWidget::pane { border: none; }
QTabBar::tab {
	background: #1f2228;
	color: #8b929c;
	padding: 9px 22px;
	border-radius: 12px;
	margin-right: 8px;
	font-size: 14px;
}
QTabBar::tab:selected { background: #2f8cff; color: #ffffff; }
QFrame#card { background: #1b1d22; border-radius: 20px; }
QLabel#avatar {
	background: #2f8cff;
	color: #ffffff;
	border-radius: 44px;
	font-size: 34px;
	font-weight: 600;
}
QLabel#cardName { font-size: 18px; font-weight: 600; }
QLabel#cardUser { color: #2f8cff; font-size: 14px; }
QLabel#cardStars { font-size: 14px; }
QLabel#giftEmoji { font-size: 46px; }
QLabel#giftName { font-size: 13px; font-weight: 600; color: #ffffff; }
QLabel#badge { color: rgba(255, 255, 255, 190); font-size: 11px; }
QLabel#count { font-size: 14px; font-weight: 600; color: #ffffff; }
QPushButton {
	background: #2f8cff;
	color: #ffffff;
	border: none;
	border-radius: 14px;
	padding: 9px 22px;
	font-size: 13px;
}
QPushButton:hover { background: #4a9bff; }
QPushButton#step {
	background: rgba(0, 0, 0, 110);
	border-radius: 10px;
	padding: 0;
	font-size: 16px;
	font-weight: 600;
}
QPushButton#step:hover { background: rgba(0, 0, 0, 170); }
QScrollBar:vertical { background: transparent; width: 8px; }
QScrollBar::handle:vertical {
	background: #3a3f48;
	border-radius: 4px;
	min-height: 30px;
}
QScrollBar::add-line:vertical, QScrollBar::sub-line:vertical { height: 0; }
)"_q;

const std::vector<Gift> &Catalog() {
	static const auto result = std::vector<Gift>{
		{ u"🧸"_q, u"Мишка"_q },
		{ u"💝"_q, u"Сердце"_q },
		{ u"🌹"_q, u"Роза"_q },
		{ u"🎂"_q, u"Торт"_q },
		{ u"💐"_q, u"Букет"_q },
		{ u"🚀"_q, u"Ракета"_q },
		{ u"🍾"_q, u"Шампанское"_q },
		{ u"🏆"_q, u"Кубок"_q },
		{ u"💍"_q, u"Кольцо"_q },
		{ u"💎"_q, u"Алмаз"_q },
		{ u"🎁"_q, u"Подарок"_q },
		{ u"🎄"_q, u"Ёлка"_q },
		{ u"🎃"_q, u"Тыква"_q },
		{ u"🧁"_q, u"Кекс"_q },
		{ u"🍀"_q, u"Клевер"_q },
		{ u"🔮"_q, u"Шар"_q },
		{ u"🕯"_q, u"Свеча"_q },
		{ u"🪄"_q, u"Палочка"_q },
		{ u"🎩"_q, u"Цилиндр"_q },
		{ u"🐸"_q, u"Лягушка"_q },
		{ u"🦆"_q, u"Утка"_q },
		{ u"🍓"_q, u"Клубника"_q },
		{ u"🌟"_q, u"Звезда"_q },
		{ u"👑"_q, u"Корона"_q },
		{ u"🐸"_q, u"Plush Pepe · NFT"_q },
		{ u"🧢"_q, u"Durov's Cap · NFT"_q },
		{ u"🔒"_q, u"Heart Locket · NFT"_q },
		{ u"🍑"_q, u"Precious Peach · NFT"_q },
		{ u"⛑"_q, u"Heroic Helmet · NFT"_q },
		{ u"💠"_q, u"Astral Shard · NFT"_q },
		{ u"💍"_q, u"Bonded Ring · NFT"_q },
		{ u"💪"_q, u"Mighty Arm · NFT"_q },
		{ u"🚬"_q, u"Vintage Cigar · NFT"_q },
		{ u"🎒"_q, u"Loot Bag · NFT"_q },
		{ u"🌹"_q, u"Eternal Rose · NFT"_q },
		{ u"⌚"_q, u"Swiss Watch · NFT"_q },
		{ u"🐱"_q, u"Scared Cat · NFT"_q },
		{ u"💎"_q, u"Diamond Ring · NFT"_q },
		{ u"🧴"_q, u"Perfume Bottle · NFT"_q },
		{ u"💀"_q, u"Electric Skull · NFT"_q },
		{ u"🪔"_q, u"Genie Lamp · NFT"_q },
		{ u"🎩"_q, u"Top Hat · NFT"_q },
		{ u"🐍"_q, u"Lunar Snake · NFT"_q },
		{ u"🗡"_q, u"Light Sword · NFT"_q },
		{ u"🦄"_q, u"Unicorn Plush · NFT"_q },
		{ u"🐉"_q, u"Jade Dragon · NFT"_q },
		{ u"🧸"_q, u"Snow Bear · NFT"_q },
		{ u"🪙"_q, u"Gold Coin · NFT"_q },
		{ u"🏺"_q, u"Ancient Vase · NFT"_q },
		{ u"🕶"_q, u"Cool Shades · NFT"_q },
		{ u"🎸"_q, u"Neon Guitar · NFT"_q },
		{ u"🛸"_q, u"Cosmic UFO · NFT"_q },
		{ u"🍄"_q, u"Magic Mushroom · NFT"_q },
		{ u"🧿"_q, u"Evil Eye · NFT"_q },
		{ u"🦅"_q, u"Golden Eagle · NFT"_q },
		{ u"🐺"_q, u"Moon Wolf · NFT"_q },
		{ u"🎭"_q, u"Venetian Mask · NFT"_q },
		{ u"🪐"_q, u"Ringed Planet · NFT"_q },
		{ u"🔔"_q, u"Crystal Bell · NFT"_q },
		{ u"📿"_q, u"Prayer Beads · NFT"_q },
		{ u"🧊"_q, u"Ice Cube · NFT"_q },
		{ u"🥂"_q, u"Toast Glasses · NFT"_q },
		{ u"🎰"_q, u"Lucky Slots · NFT"_q },
		{ u"🏵"_q, u"Rosette · NFT"_q },
	};
	return result;
}

bool PostLocalNote(const QString &text) {
	const auto window = Core::App().activePrimaryWindow();
	const auto controller = window ? window->sessionController() : nullptr;
	if (!controller) {
		return false;
	}
	const auto history = controller->activeChatCurrent().history();
	if (!history) {
		return false;
	}
	auto &session = history->session();
	using Flag = MTPDmessageService::Flag;
	const auto message = MTP_messageService(
		MTP_flags(Flag::f_out | Flag::f_from_id),
		MTP_int(0),
		peerToMTP(session.userPeerId()),
		peerToMTP(history->peer->id),
		MTPPeer(),
		MTPMessageReplyHeader(),
		MTP_int(base::unixtime::now()),
		MTP_messageActionCustomAction(MTP_string(text)),
		MTPMessageReactions(),
		MTPint());
	const auto item = history->makeMessage(
		session.data().nextLocalMessageId(),
		message.c_messageService(),
		MessageFlag::Local);
	history->addNewLocalMessage(item);
	return true;
}

QString FormatStars(qint64 amount) {
	return QLocale(QLocale::English).toString(amount).replace(',', ' ');
}

} // namespace

bool PostChatNote(const QString &text) {
	return PostLocalNote(text);
}

void ShowEditor(QWidget *parent) {
	auto dialog = new QDialog(parent);
	dialog->setAttribute(Qt::WA_DeleteOnClose);
	dialog->setWindowTitle(u"Локальные моды"_q);
	dialog->setStyleSheet(kStyle);
	dialog->resize(1120, 740);

	auto stored = QSettings(Path(), QSettings::IniFormat);
	const auto &catalog = Catalog();
	auto saved = std::vector<int>(catalog.size(), 0);
	for (const auto &entry : stored.value(u"profile/gift_counts"_q)
		.toStringList()) {
		const auto parts = entry.split(':');
		auto okIndex = false;
		auto okCount = false;
		const auto index = parts.value(0).toInt(&okIndex);
		const auto count = parts.value(1).toInt(&okCount);
		if (okIndex && okCount && index >= 0 && index < int(saved.size())) {
			saved[index] = qBound(0, count, kMaxCount);
		}
	}

	auto root = new QVBoxLayout(dialog);
	root->setContentsMargins(24, 20, 24, 20);
	root->setSpacing(14);

	auto title = new QLabel(u"Локальные моды"_q, dialog);
	title->setObjectName(u"title"_q);
	root->addWidget(title);

	auto enabled = new QCheckBox(u"Включить моды"_q, dialog);
	enabled->setChecked(Enabled());
	root->addWidget(enabled);

	auto body = new QHBoxLayout();
	body->setSpacing(20);
	root->addLayout(body, 1);

	auto left = new QVBoxLayout();
	left->setSpacing(10);
	body->addLayout(left, 3);

	auto form = new QFormLayout();
	form->setLabelAlignment(Qt::AlignLeft);
	form->setHorizontalSpacing(14);
	form->setVerticalSpacing(10);
	auto name = new QLineEdit(u"Твой профиль"_q, dialog);
	name->setMaxLength(48);
	form->addRow(u"Имя в предпросмотре"_q, name);
	auto username = new QLineEdit(
		stored.value(u"profile/username"_q).toString(),
		dialog);
	username->setMaxLength(64);
	username->setPlaceholderText(u"username; пусто — настоящий"_q);
	form->addRow(u"Username"_q, username);
	auto phone = new QLineEdit(
		stored.value(u"profile/phone"_q).toString(),
		dialog);
	phone->setMaxLength(24);
	phone->setPlaceholderText(u"+998 90 123 45 67; пусто — настоящий"_q);
	form->addRow(u"Номер"_q, phone);
	auto stars = new QLineEdit(
		stored.value(u"profile/stars"_q).toString(),
		dialog);
	stars->setMaxLength(13);
	stars->setPlaceholderText(u"баланс Stars; пусто — настоящий"_q);
	form->addRow(u"Звёзды"_q, stars);
	left->addLayout(form);

	auto spins = std::make_shared<std::vector<QSpinBox*>>();
	auto cards = std::make_shared<std::vector<QFrame*>>();
	auto gridHost = new QWidget(dialog);
	gridHost->setObjectName(u"gridHost"_q);
	auto grid = new QGridLayout(gridHost);
	grid->setContentsMargins(0, 0, 0, 0);
	grid->setSpacing(12);
	for (auto i = 0; i != int(catalog.size()); ++i) {
		const auto &gift = catalog[i];
		auto spin = new QSpinBox(dialog);
		spin->hide();
		spin->setRange(0, kMaxCount);
		spin->setValue(saved[i]);
		spins->push_back(spin);

		auto frame = new QFrame(gridHost);
		frame->setObjectName(u"gift"_q);
		frame->setMinimumHeight(172);
		const auto hue = (i * 47) % 360;
		const auto first = QColor::fromHsv(hue, 130, 170).name();
		const auto second = QColor::fromHsv((hue + 35) % 360, 150, 95).name();
		auto layout = new QVBoxLayout(frame);
		layout->setContentsMargins(10, 10, 10, 10);
		layout->setSpacing(2);
		auto badge = new QLabel(
			gift.name.endsWith(u"NFT"_q) ? u"NFT"_q : u"подарок"_q,
			frame);
		badge->setObjectName(u"badge"_q);
		badge->setAlignment(Qt::AlignRight);
		layout->addWidget(badge);
		auto emoji = new QLabel(gift.emoji, frame);
		emoji->setObjectName(u"giftEmoji"_q);
		emoji->setAlignment(Qt::AlignCenter);
		layout->addWidget(emoji, 1);
		auto nameLabel = new QLabel(gift.name, frame);
		nameLabel->setObjectName(u"giftName"_q);
		nameLabel->setAlignment(Qt::AlignCenter);
		nameLabel->setWordWrap(true);
		layout->addWidget(nameLabel);
		auto controls = new QHBoxLayout();
		auto minus = new QPushButton(u"−"_q, frame);
		minus->setObjectName(u"step"_q);
		minus->setFixedSize(34, 28);
		auto plus = new QPushButton(u"+"_q, frame);
		plus->setObjectName(u"step"_q);
		plus->setFixedSize(34, 28);
		auto countLabel = new QLabel(frame);
		countLabel->setObjectName(u"count"_q);
		countLabel->setAlignment(Qt::AlignCenter);
		controls->addWidget(minus);
		controls->addWidget(countLabel, 1);
		controls->addWidget(plus);
		layout->addLayout(controls);

		const auto restyle = [=] {
			const auto count = spin->value();
			countLabel->setText(count
				? (u"×"_q + QString::number(count))
				: u"—"_q);
			frame->setStyleSheet(
				u"QFrame#gift { background: qlineargradient(x1:0, y1:0, x2:1, y2:1, stop:0 %1, stop:1 %2); border-radius: 18px; border: 2px solid %3; }"_q
					.arg(first, second, count
						? u"#ffffff"_q
						: u"transparent"_q));
		};
		restyle();
		QObject::connect(spin, &QSpinBox::valueChanged, frame, restyle);
		QObject::connect(plus, &QPushButton::clicked, spin, [=] {
			spin->setValue(spin->value() + 1);
		});
		QObject::connect(minus, &QPushButton::clicked, spin, [=] {
			spin->setValue(spin->value() - 1);
		});
		cards->push_back(frame);
	}
	auto scroll = new QScrollArea(dialog);
	scroll->setWidgetResizable(true);
	scroll->setFrameShape(QFrame::NoFrame);
	scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
	scroll->setStyleSheet(
		u"QScrollArea { background: transparent; border: none; } QScrollArea > QWidget > QWidget { background: transparent; }"_q);
	scroll->setWidget(gridHost);

	auto filterRow = new QHBoxLayout();
	auto search = new QLineEdit(dialog);
	search->setPlaceholderText(u"Быстрый поиск"_q);
	search->setClearButtonEnabled(true);
	auto kindFilter = new QComboBox(dialog);
	kindFilter->addItem(u"Все"_q);
	kindFilter->addItem(u"Обычные"_q);
	kindFilter->addItem(u"NFT"_q);
	auto picked = new QComboBox(dialog);
	picked->addItem(u"Любые"_q);
	picked->addItem(u"Выбранные"_q);
	filterRow->addWidget(search, 1);
	filterRow->addWidget(kindFilter);
	filterRow->addWidget(picked);
	const auto applyFilter = [=] {
		const auto query = search->text().trimmed();
		auto position = 0;
		for (auto i = 0; i != int(cards->size()); ++i) {
			grid->removeWidget((*cards)[i]);
		}
		for (auto i = 0; i != int(cards->size()); ++i) {
			const auto nft = catalog[i].name.endsWith(u"NFT"_q);
			const auto visible = (kindFilter->currentIndex() == 0
				|| (kindFilter->currentIndex() == 1 && !nft)
				|| (kindFilter->currentIndex() == 2 && nft))
				&& (picked->currentIndex() == 0 || (*spins)[i]->value() > 0)
				&& (query.isEmpty()
					|| catalog[i].name.contains(query, Qt::CaseInsensitive));
			(*cards)[i]->setVisible(visible);
			if (visible) {
				grid->addWidget((*cards)[i], position / 3, position % 3);
				++position;
			}
		}
		for (auto column = 0; column != 3; ++column) {
			grid->setColumnStretch(column, 1);
		}
	};
	applyFilter();
	QObject::connect(search, &QLineEdit::textChanged, dialog, applyFilter);
	QObject::connect(
		kindFilter,
		&QComboBox::currentIndexChanged,
		dialog,
		applyFilter);
	QObject::connect(
		picked,
		&QComboBox::currentIndexChanged,
		dialog,
		applyFilter);

	auto tabs = new QTabWidget(dialog);
	auto giftsPage = new QWidget(tabs);
	auto giftsLayout = new QVBoxLayout(giftsPage);
	giftsLayout->setContentsMargins(0, 10, 0, 0);
	giftsLayout->addLayout(filterRow);
	giftsLayout->addWidget(scroll, 1);
	tabs->addTab(giftsPage, u"Подарки"_q);

	auto txPage = new QWidget(tabs);
	auto txLayout = new QVBoxLayout(txPage);
	txLayout->setContentsMargins(0, 10, 0, 0);
	auto txTable = new QTableWidget(0, 4, txPage);
	txTable->setHorizontalHeaderLabels(QStringList{
		u"Тип"_q,
		u"Подарок"_q,
		u"Звёзды"_q,
		QString(),
	});
	txTable->verticalHeader()->hide();
	txTable->horizontalHeader()->setSectionResizeMode(
		1,
		QHeaderView::Stretch);
	txTable->setSelectionMode(QAbstractItemView::NoSelection);
	txTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
	txTable->setShowGrid(false);
	txTable->verticalHeader()->setDefaultSectionSize(44);
	txLayout->addWidget(txTable, 1);
	auto txAdd = new QPushButton(u"Добавить запись"_q, txPage);
	txLayout->addWidget(txAdd, 0, Qt::AlignLeft);
	auto txHint = new QLabel(
		u"Записи появляются в списке транзакций Stars с пометкой «локально»."_q,
		txPage);
	txHint->setObjectName(u"hint"_q);
	txHint->setWordWrap(true);
	txLayout->addWidget(txHint);
	tabs->addTab(txPage, u"Транзакции"_q);

	auto sendPage = new QWidget(tabs);
	auto sendLayout = new QVBoxLayout(sendPage);
	sendLayout->setContentsMargins(0, 10, 0, 0);
	sendLayout->setSpacing(10);
	auto sendHint = new QLabel(
		u"Передать можно только подарок, который есть у тебя в списке. Откройте нужный чат, выберите подарок и нажмите кнопку: в чате появится локальная строка, видная только в этом клиенте. Не забудь сохранить."_q,
		sendPage);
	sendHint->setObjectName(u"hint"_q);
	sendHint->setWordWrap(true);
	sendLayout->addWidget(sendHint);
	auto sendBox = new QComboBox(sendPage);
	sendLayout->addWidget(sendBox);
	auto sendNote = new QLineEdit(sendPage);
	sendNote->setPlaceholderText(u"подпись (необязательно)"_q);
	sendLayout->addWidget(sendNote);
	auto sendButton = new QPushButton(u"Передать в открытый чат"_q, sendPage);
	sendLayout->addWidget(sendButton, 0, Qt::AlignLeft);
	sendLayout->addStretch(1);
	tabs->addTab(sendPage, u"Передача"_q);
	const auto refillOwned = [=] {
		sendBox->clear();
		for (auto i = 0; i != int(catalog.size()); ++i) {
			const auto count = (*spins)[i]->value();
			if (count > 0) {
				sendBox->addItem(
					catalog[i].emoji + u" "_q + catalog[i].name
						+ u"  ×"_q + QString::number(count),
					i);
			}
		}
	};
	refillOwned();
	for (const auto spin : *spins) {
		QObject::connect(spin, &QSpinBox::valueChanged, sendPage, refillOwned);
	}
	QObject::connect(sendButton, &QPushButton::clicked, dialog, [=] {
		if (sendBox->currentIndex() < 0) {
			QMessageBox::information(
				dialog,
				u"Передача"_q,
				u"Сначала добавь подарок на вкладке «Подарки»."_q);
			return;
		}
		const auto index = sendBox->currentData().toInt();
		const auto &gift = catalog[index];
		auto text = u"🎁 Вы передали подарок «"_q + gift.emoji
			+ u" "_q + gift.name + u"»"_q;
		const auto note = sendNote->text().trimmed();
		if (!note.isEmpty()) {
			text += u": "_q + note;
		}
		text += u" · локально"_q;
		if (!PostLocalNote(text)) {
			QMessageBox::information(
				dialog,
				u"Передача"_q,
				u"Открой чат, в который нужно «передать» подарок, и повтори."_q);
			return;
		}
		(*spins)[index]->setValue((*spins)[index]->value() - 1);
	});
	left->addWidget(tabs, 1);

	const auto addTransaction = [=](
			bool in,
			int gift,
			int amount,
			qint64 date) {
		const auto row = txTable->rowCount();
		txTable->insertRow(row);
		auto kind = new QComboBox(txTable);
		kind->addItem(u"Покупка"_q);
		kind->addItem(u"Получено"_q);
		kind->setCurrentIndex(in ? 1 : 0);
		kind->setProperty("date", date);
		txTable->setCellWidget(row, 0, kind);
		auto giftBox = new QComboBox(txTable);
		for (const auto &entry : Catalog()) {
			giftBox->addItem(entry.emoji + u" "_q + entry.name);
		}
		giftBox->setCurrentIndex(gift);
		txTable->setCellWidget(row, 1, giftBox);
		auto amountSpin = new QSpinBox(txTable);
		amountSpin->setRange(1, 1'000'000'000);
		amountSpin->setValue(amount);
		txTable->setCellWidget(row, 2, amountSpin);
		auto remove = new QPushButton(u"✕"_q, txTable);
		QObject::connect(remove, &QPushButton::clicked, txTable, [=] {
			for (auto i = 0; i != txTable->rowCount(); ++i) {
				if (txTable->cellWidget(i, 3) == remove) {
					txTable->removeRow(i);
					break;
				}
			}
		});
		txTable->setCellWidget(row, 3, remove);
	};
	for (const auto &item : Transactions(false)) {
		auto index = 0;
		for (auto i = 0; i != int(catalog.size()); ++i) {
			if (item.title == catalog[i].emoji + u" "_q + catalog[i].name) {
				index = i;
				break;
			}
		}
		addTransaction(item.in, index, int(item.stars), item.date);
	}
	QObject::connect(txAdd, &QPushButton::clicked, dialog, [=] {
		addTransaction(false, 0, 50, QDateTime::currentSecsSinceEpoch());
	});

	auto card = new QFrame(dialog);
	card->setObjectName(u"card"_q);
	auto cardLayout = new QVBoxLayout(card);
	cardLayout->setContentsMargins(20, 24, 20, 24);
	cardLayout->setSpacing(8);
	auto previewTitle = new QLabel(u"Предпросмотр профиля"_q, card);
	previewTitle->setObjectName(u"hint"_q);
	previewTitle->setAlignment(Qt::AlignCenter);
	cardLayout->addWidget(previewTitle);
	auto avatar = new QLabel(card);
	avatar->setObjectName(u"avatar"_q);
	avatar->setFixedSize(88, 88);
	avatar->setAlignment(Qt::AlignCenter);
	cardLayout->addWidget(avatar, 0, Qt::AlignHCenter);
	auto cardName = new QLabel(card);
	cardName->setObjectName(u"cardName"_q);
	cardName->setAlignment(Qt::AlignCenter);
	cardLayout->addWidget(cardName);
	auto cardUser = new QLabel(card);
	cardUser->setObjectName(u"cardUser"_q);
	cardUser->setAlignment(Qt::AlignCenter);
	cardLayout->addWidget(cardUser);
	auto cardStars = new QLabel(card);
	cardStars->setObjectName(u"cardStars"_q);
	cardStars->setAlignment(Qt::AlignCenter);
	cardLayout->addWidget(cardStars);
	auto cardGiftsTitle = new QLabel(u"Подарки"_q, card);
	cardGiftsTitle->setObjectName(u"hint"_q);
	cardGiftsTitle->setAlignment(Qt::AlignCenter);
	cardLayout->addSpacing(8);
	cardLayout->addWidget(cardGiftsTitle);
	auto cardGifts = new QLabel(card);
	cardGifts->setAlignment(Qt::AlignCenter);
	cardGifts->setWordWrap(true);
	cardGifts->setTextFormat(Qt::RichText);
	cardLayout->addWidget(cardGifts);
	cardLayout->addStretch(1);
	auto note = new QLabel(
		u"Предпросмотр и подарки видны только в этой копии клиента."_q,
		card);
	note->setObjectName(u"hint"_q);
	note->setWordWrap(true);
	note->setAlignment(Qt::AlignCenter);
	cardLayout->addWidget(note);
	body->addWidget(card, 2);

	const auto refresh = [=] {
		const auto shown = name->text().trimmed();
		avatar->setText(shown.isEmpty() ? u"?"_q : shown.left(1).toUpper());
		cardName->setText(shown);
		auto nick = username->text().trimmed();
		if (nick.startsWith('@')) {
			nick.remove(0, 1);
		}
		cardUser->setText(nick.isEmpty() ? u"—"_q : (u"@"_q + nick));
		auto valid = false;
		const auto amount = stars->text().trimmed().toLongLong(&valid);
		cardStars->setText(valid
			? (u"⭐ "_q + FormatStars(amount))
			: u"⭐ настоящий баланс"_q);
		auto html = QString();
		for (auto i = 0; i != int(catalog.size()); ++i) {
			const auto count = (*spins)[i]->value();
			if (!count) {
				continue;
			}
			html += u"<span style='font-size:24px'>"_q + catalog[i].emoji
				+ u"</span><span style='color:#7b8794'> ×"_q
				+ QString::number(count) + u"</span>&nbsp;&nbsp; "_q;
		}
		cardGifts->setText(html.isEmpty()
			? u"<span style='color:#7b8794'>нет подарков</span>"_q
			: html);
	};
	refresh();
	QObject::connect(name, &QLineEdit::textChanged, dialog, refresh);
	QObject::connect(username, &QLineEdit::textChanged, dialog, refresh);
	QObject::connect(stars, &QLineEdit::textChanged, dialog, refresh);
	for (const auto spin : *spins) {
		QObject::connect(spin, &QSpinBox::valueChanged, dialog, refresh);
	}

	auto buttons = new QDialogButtonBox(
		QDialogButtonBox::Save | QDialogButtonBox::Cancel,
		dialog);
	root->addWidget(buttons);
	QObject::connect(
		buttons,
		&QDialogButtonBox::rejected,
		dialog,
		&QDialog::reject);
	QObject::connect(buttons, &QDialogButtonBox::accepted, dialog, [=] {
		const auto amount = stars->text().trimmed();
		auto valid = false;
		const auto count = amount.toLongLong(&valid);
		if (!amount.isEmpty()
			&& (!valid || count < 0 || count > kMaxStars)) {
			QMessageBox::warning(
				dialog,
				u"Звёзды"_q,
				u"Введите целое число от 0 до 1000000000000."_q);
			return;
		}
		auto counts = QStringList();
		auto shown = QStringList();
		for (auto i = 0; i != int(catalog.size()); ++i) {
			const auto value = (*spins)[i]->value();
			if (!value) {
				continue;
			}
			counts.push_back(QString::number(i) + u":"_q + QString::number(value));
			shown.push_back(catalog[i].emoji + u" "_q + catalog[i].name
				+ (value > 1 ? (u" ×"_q + QString::number(value)) : QString()));
		}
		auto transactions = QStringList();
		for (auto i = 0; i != txTable->rowCount(); ++i) {
			const auto kind = qobject_cast<QComboBox*>(
				txTable->cellWidget(i, 0));
			const auto giftBox = qobject_cast<QComboBox*>(
				txTable->cellWidget(i, 1));
			const auto amountSpin = qobject_cast<QSpinBox*>(
				txTable->cellWidget(i, 2));
			if (!kind || !giftBox || !amountSpin) {
				continue;
			}
			const auto &gift = catalog[giftBox->currentIndex()];
			auto date = kind->property("date").toLongLong();
			if (!date) {
				date = QDateTime::currentSecsSinceEpoch();
			}
			transactions.push_back(
				QString(kind->currentIndex() == 1 ? u"in"_q : u"out"_q)
				+ u";"_q + QString::number(date)
				+ u";"_q + QString::number(amountSpin->value())
				+ u";"_q + gift.emoji + u" "_q + gift.name);
		}
		auto nick = username->text().trimmed();
		if (nick.startsWith('@')) {
			nick.remove(0, 1);
		}
		auto out = QSettings(Path(), QSettings::IniFormat);
		out.setValue(u"profile/transactions"_q, transactions);
		out.setValue(u"mods/enabled"_q, enabled->isChecked());
		out.setValue(u"profile/username"_q, nick);
		out.setValue(u"profile/phone"_q, phone->text().trimmed());
		out.setValue(u"profile/stars"_q, amount);
		out.setValue(u"profile/gift_counts"_q, counts);
		out.setValue(u"profile/gifts"_q, shown);
		out.sync();
		if (out.status() != QSettings::NoError) {
			QMessageBox::warning(
				dialog,
				u"Не удалось сохранить"_q,
				u"Нет доступа к local-mods.ini рядом с приложением."_q);
			return;
		}
		dialog->accept();
	});
	dialog->open();
}

} // namespace Info::Profile::LocalMods
