#pragma once

#include <QtCore/QCoreApplication>
#include <QtCore/QSettings>
#include <QtCore/QStringList>

#include <map>
#include <optional>
#include <set>
#include <utility>
#include <vector>

namespace Info::Profile::LocalMods {

inline QString Path() {
	return QCoreApplication::applicationDirPath() + u"/local-mods.ini"_q;
}

inline bool Enabled() {
	auto settings = QSettings(Path(), QSettings::IniFormat);
	return settings.value(u"mods/enabled"_q, false).toBool();
}

inline bool GhostMode() {
	auto settings = QSettings(Path(), QSettings::IniFormat);
	return settings.value(u"mods/enabled"_q, false).toBool()
		&& settings.value(u"mods/ghost"_q, false).toBool();
}

// Set after you send a message: from then on you are shown online
// normally, until the client goes offline again.
inline bool &GhostRevealed() {
	static auto revealed = false;
	return revealed;
}

// True when ghost mode should hide this kind of activity right now.
inline bool GhostHides() {
	return GhostMode() && !GhostRevealed();
}

// Separate from ghost mode, off by default.
inline bool HideTyping() {
	auto settings = QSettings(Path(), QSettings::IniFormat);
	return settings.value(u"mods/enabled"_q, false).toBool()
		&& settings.value(u"mods/hide_typing"_q, false).toBool();
}

inline bool SaveDeleted() {
	auto settings = QSettings(Path(), QSettings::IniFormat);
	return settings.value(u"mods/enabled"_q, false).toBool()
		&& settings.value(u"mods/save_deleted"_q, false).toBool();
}

inline bool EditHistory() {
	auto settings = QSettings(Path(), QSettings::IniFormat);
	return settings.value(u"mods/enabled"_q, false).toBool()
		&& settings.value(u"mods/edit_history"_q, false).toBool();
}

// Earlier versions of edited messages, for this run only.
struct EditVersions {
	QString current;
	QStringList previous;
};

inline EditVersions &EditVersionsFor(quint64 peer, qint64 msg) {
	static auto result = std::map<std::pair<quint64, qint64>, EditVersions>();
	return result[{ peer, msg }];
}

// Messages kept on screen after their deletion, for this run only.
inline std::set<std::pair<quint64, qint64>> &DeletedMessages() {
	static auto result = std::set<std::pair<quint64, qint64>>();
	return result;
}

inline void MarkDeleted(quint64 peer, qint64 msg) {
	DeletedMessages().emplace(peer, msg);
}

inline bool IsDeleted(quint64 peer, qint64 msg) {
	const auto &list = DeletedMessages();
	return !list.empty() && list.contains({ peer, msg });
}

inline QStringList Gifts() {
	auto settings = QSettings(Path(), QSettings::IniFormat);
	return settings.value(u"profile/gifts"_q).toStringList().mid(0, 64);
}

inline std::optional<qint64> Stars() {
	auto settings = QSettings(Path(), QSettings::IniFormat);
	auto valid = false;
	const auto stars = settings.value(u"profile/stars"_q).toLongLong(&valid);
	return (settings.value(u"mods/enabled"_q, false).toBool()
		&& valid
		&& stars >= 0
		&& stars <= 1'000'000'000'000LL)
		? std::make_optional(stars)
		: std::nullopt;
}

inline QString Username() {
	auto settings = QSettings(Path(), QSettings::IniFormat);
	return settings.value(u"mods/enabled"_q, false).toBool()
		? settings.value(u"profile/username"_q).toString().trimmed()
		: QString();
}

inline QString Phone() {
	auto settings = QSettings(Path(), QSettings::IniFormat);
	if (!settings.value(u"mods/enabled"_q, false).toBool()) {
		return QString();
	}
	auto digits = QString();
	for (const auto ch : settings.value(u"profile/phone"_q).toString()) {
		if (ch.isDigit()) {
			digits += ch;
		}
	}
	return (digits.size() >= 5 && digits.size() <= 15)
		? digits
		: QString();
}

inline bool TopUpEnabled() {
	auto settings = QSettings(Path(), QSettings::IniFormat);
	return settings.value(u"mods/enabled"_q, false).toBool()
		&& settings.value(u"profile/local_topup"_q, true).toBool();
}

inline void AddLocalTopUp(qint64 realBalance, qint64 stars, qint64 date) {
	auto settings = QSettings(Path(), QSettings::IniFormat);
	auto valid = false;
	auto base = settings.value(u"profile/stars"_q).toLongLong(&valid);
	if (!valid || base < 0) {
		base = realBalance;
	}
	settings.setValue(
		u"profile/stars"_q,
		qMin(base + stars, qint64(1'000'000'000'000LL)));
	auto list = settings.value(u"profile/transactions"_q).toStringList();
	list.push_back(u"in;%1;%2;%3"_q.arg(date).arg(stars).arg(
		u"Пополнение Stars"_q));
	settings.setValue(u"profile/transactions"_q, list);
	settings.sync();
}

inline void DecrementGiftLine(int line) {
	auto settings = QSettings(Path(), QSettings::IniFormat);
	auto gifts = settings.value(u"profile/gifts"_q).toStringList();
	auto counts = settings.value(u"profile/gift_counts"_q).toStringList();
	if (line < 0 || line >= gifts.size()) {
		return;
	}
	auto text = gifts[line];
	const auto times = text.lastIndexOf(QChar(0xD7));
	auto count = 1;
	if (times > 0) {
		count = qMax(1, text.mid(times + 1).trimmed().toInt());
		text = text.left(times).trimmed();
	}
	--count;
	if (count <= 0) {
		gifts.removeAt(line);
		if (line < counts.size()) {
			counts.removeAt(line);
		}
	} else {
		gifts[line] = (count > 1)
			? (text + u" \u00D7"_q + QString::number(count))
			: text;
		if (line < counts.size()) {
			const auto parts = counts[line].split(':');
			counts[line] = parts.value(0)
				+ u":"_q + QString::number(count);
		}
	}
	settings.setValue(u"profile/gifts"_q, gifts);
	settings.setValue(u"profile/gift_counts"_q, counts);
	settings.sync();
}

struct Transaction {
	bool in = false;
	qint64 date = 0;
	qint64 stars = 0;
	QString title;
};

inline std::vector<Transaction> Transactions(bool requireEnabled = true) {
	auto result = std::vector<Transaction>();
	if (requireEnabled && !Enabled()) {
		return result;
	}
	auto settings = QSettings(Path(), QSettings::IniFormat);
	for (const auto &line
		: settings.value(u"profile/transactions"_q).toStringList()) {
		const auto parts = line.split(';');
		if (parts.size() < 4) {
			continue;
		}
		auto okDate = false;
		auto okStars = false;
		const auto date = parts[1].toLongLong(&okDate);
		const auto stars = parts[2].toLongLong(&okStars);
		if (okDate && okStars && stars > 0 && stars <= 1'000'000'000LL) {
			result.push_back({
				.in = (parts[0] == u"in"_q),
				.date = date,
				.stars = stars,
				.title = parts[3],
			});
		}
	}
	return result;
}

struct Nft {
	quint64 giftId = 0;
	quint64 modelId = 0;
	quint64 patternId = 0;
	quint64 backdropId = 0;
	int number = 0;
	QString label;
};

inline std::vector<Nft> Nfts() {
	auto result = std::vector<Nft>();
	auto settings = QSettings(Path(), QSettings::IniFormat);
	for (const auto &line
		: settings.value(u"profile/nfts"_q).toStringList()) {
		const auto parts = line.split(';');
		if (parts.size() < 6) {
			continue;
		}
		result.push_back({
			.giftId = parts[0].toULongLong(),
			.modelId = parts[1].toULongLong(),
			.patternId = parts[2].toULongLong(),
			.backdropId = parts[3].toULongLong(),
			.number = parts[4].toInt(),
			.label = parts[5],
		});
	}
	return result;
}

inline void SaveNfts(const std::vector<Nft> &list) {
	auto lines = QStringList();
	for (const auto &nft : list) {
		auto label = nft.label;
		label.replace(';', ' ');
		lines.push_back(QString::number(nft.giftId)
			+ u";"_q + QString::number(nft.modelId)
			+ u";"_q + QString::number(nft.patternId)
			+ u";"_q + QString::number(nft.backdropId)
			+ u";"_q + QString::number(nft.number)
			+ u";"_q + label);
	}
	auto settings = QSettings(Path(), QSettings::IniFormat);
	settings.setValue(u"profile/nfts"_q, lines);
	settings.sync();
}

} // namespace Info::Profile::LocalMods
