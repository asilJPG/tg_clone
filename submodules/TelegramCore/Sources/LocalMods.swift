import Foundation

public enum LocalMods {
    private static let enabledKey = "localMods.enabled"
    private static let usernameKey = "localMods.username"
    private static let phoneKey = "localMods.phone"
    private static let starsKey = "localMods.stars"
    private static let giftsKey = "localMods.gifts"

    public static var enabled: Bool {
        get {
            return UserDefaults.standard.bool(forKey: enabledKey)
        }
        set {
            UserDefaults.standard.set(newValue, forKey: enabledKey)
        }
    }

    public static var rawUsername: String {
        return UserDefaults.standard.string(forKey: usernameKey) ?? ""
    }

    public static var rawPhone: String {
        return UserDefaults.standard.string(forKey: phoneKey) ?? ""
    }

    public static var rawStars: String {
        return UserDefaults.standard.string(forKey: starsKey) ?? ""
    }

    public static func save(username: String, phone: String, stars: String) {
        UserDefaults.standard.set(username, forKey: usernameKey)
        UserDefaults.standard.set(phone, forKey: phoneKey)
        UserDefaults.standard.set(stars, forKey: starsKey)
    }

    public static var username: String? {
        guard enabled else {
            return nil
        }
        let value = rawUsername.trimmingCharacters(in: .whitespaces)
        if value.isEmpty {
            return nil
        }
        return value.hasPrefix("@") ? String(value.dropFirst()) : value
    }

    public static var phone: String? {
        guard enabled else {
            return nil
        }
        let digits = rawPhone.filter { $0.isNumber }
        return (digits.count >= 5 && digits.count <= 15) ? digits : nil
    }

    public static var stars: Int64? {
        guard enabled, let value = Int64(rawStars.filter { $0.isNumber }) else {
            return nil
        }
        return (value >= 0 && value <= 1_000_000_000_000) ? value : nil
    }

    public static var gifts: [String] {
        get {
            guard enabled else {
                return []
            }
            return UserDefaults.standard.stringArray(forKey: giftsKey) ?? []
        }
        set {
            UserDefaults.standard.set(newValue, forKey: giftsKey)
        }
    }

    public static var rawGifts: [String: Int] {
        var result: [String: Int] = [:]
        for entry in UserDefaults.standard.stringArray(forKey: giftsKey) ?? [] {
            let parts = entry.split(separator: ":")
            if parts.count == 2, let count = Int(parts[1]), count > 0 {
                result[String(parts[0])] = count
            }
        }
        return result
    }

    public static func setGiftCount(id: Int64, count: Int) {
        var all = rawGifts
        if count <= 0 {
            all.removeValue(forKey: String(id))
        } else {
            all[String(id)] = min(count, 60)
        }
        UserDefaults.standard.set(all.map { "\($0.key):\($0.value)" }.sorted(), forKey: giftsKey)
        notifyChanged()
    }

    public static func clearGifts() {
        UserDefaults.standard.set([String](), forKey: giftsKey)
        notifyChanged()
    }

    public struct LocalTransaction {
        public let incoming: Bool
        public let date: Int32
        public let stars: Int64
        public let title: String
    }

    private static let transactionsKey = "localMods.transactions"
    private static let topUpKey = "localMods.topUp"

    public static var topUpEnabled: Bool {
        get {
            if UserDefaults.standard.object(forKey: topUpKey) == nil {
                return true
            }
            return UserDefaults.standard.bool(forKey: topUpKey)
        }
        set {
            UserDefaults.standard.set(newValue, forKey: topUpKey)
        }
    }

    public static var transactions: [LocalTransaction] {
        guard enabled else {
            return []
        }
        var result: [LocalTransaction] = []
        for line in UserDefaults.standard.stringArray(forKey: transactionsKey) ?? [] {
            let parts = line.split(separator: "|", maxSplits: 3, omittingEmptySubsequences: false)
            if parts.count == 4, let date = Int32(parts[1]), let stars = Int64(parts[2]) {
                result.append(LocalTransaction(incoming: parts[0] == "in", date: date, stars: stars, title: String(parts[3])))
            }
        }
        return result
    }

    public static func addTransaction(incoming: Bool, stars: Int64, title: String) {
        var lines = UserDefaults.standard.stringArray(forKey: transactionsKey) ?? []
        lines.insert("\(incoming ? "in" : "out")|\(Int32(Date().timeIntervalSince1970))|\(stars)|\(title.replacingOccurrences(of: "|", with: " "))", at: 0)
        UserDefaults.standard.set(Array(lines.prefix(200)), forKey: transactionsKey)
    }

    public static func clearTransactions() {
        UserDefaults.standard.set([String](), forKey: transactionsKey)
    }

    public static func spendStars(_ amount: Int64, title: String) {
        let current = Int64(rawStars.filter { $0.isNumber }) ?? 0
        UserDefaults.standard.set(String(max(0, current - amount)), forKey: starsKey)
        addTransaction(incoming: false, stars: amount, title: title)
    }

    public static func addLocalTopUp(stars: Int64) {
        let current = Int64(rawStars.filter { $0.isNumber }) ?? 0
        UserDefaults.standard.set(String(min(current + stars, 1_000_000_000_000)), forKey: starsKey)
        addTransaction(incoming: true, stars: stars, title: "Пополнение Stars")
    }

    public struct Nft: Equatable {
        public var giftId: Int64
        public var model: Int
        public var pattern: Int
        public var backdrop: Int
        public var number: Int32

        public init(giftId: Int64, model: Int, pattern: Int, backdrop: Int, number: Int32) {
            self.giftId = giftId
            self.model = model
            self.pattern = pattern
            self.backdrop = backdrop
            self.number = number
        }
    }

    private static let nftsKey = "localMods.nfts"

    public static var allNfts: [Nft] {
        var result: [Nft] = []
        for line in UserDefaults.standard.stringArray(forKey: nftsKey) ?? [] {
            let parts = line.split(separator: ";")
            if parts.count == 5, let giftId = Int64(parts[0]), let model = Int(parts[1]), let pattern = Int(parts[2]), let backdrop = Int(parts[3]), let number = Int32(parts[4]) {
                result.append(Nft(giftId: giftId, model: model, pattern: pattern, backdrop: backdrop, number: number))
            }
        }
        return result
    }

    public static var nfts: [Nft] {
        return enabled ? allNfts : []
    }

    public static func saveNfts(_ list: [Nft]) {
        UserDefaults.standard.set(list.prefix(500).map { "\($0.giftId);\($0.model);\($0.pattern);\($0.backdrop);\($0.number)" }, forKey: nftsKey)
        notifyChanged()
    }

    public static let didChange = Notification.Name("localMods.didChange")

    public static func notifyChanged() {
        NotificationCenter.default.post(name: didChange, object: nil)
    }

    public static func isNftHidden(giftId: Int64, number: Int32) -> Bool {
        let hidden = UserDefaults.standard.stringArray(forKey: "localMods.hiddenNfts") ?? []
        return hidden.contains("\(giftId):\(number)")
    }

    public static func setNftHidden(giftId: Int64, number: Int32, hidden: Bool) {
        var list = UserDefaults.standard.stringArray(forKey: "localMods.hiddenNfts") ?? []
        let key = "\(giftId):\(number)"
        list.removeAll(where: { $0 == key })
        if hidden {
            list.append(key)
        }
        UserDefaults.standard.set(list, forKey: "localMods.hiddenNfts")
        notifyChanged()
    }

    public static func valueKey(_ nft: Nft) -> String {
        return "\(nft.giftId):\(nft.model):\(nft.pattern):\(nft.backdrop)"
    }

    public static func cachedValue(key: String) -> (Int64, String)? {
        let map = UserDefaults.standard.dictionary(forKey: "localMods.values") as? [String: String] ?? [:]
        guard let value = map[key] else {
            return nil
        }
        let parts = value.split(separator: "|")
        if parts.count == 2, let cents = Int64(parts[0]) {
            return (cents, String(parts[1]))
        }
        return nil
    }

    public static func setCachedValue(key: String, cents: Int64, currency: String) {
        var map = UserDefaults.standard.dictionary(forKey: "localMods.values") as? [String: String] ?? [:]
        map[key] = "\(cents)|\(currency)"
        UserDefaults.standard.set(map, forKey: "localMods.values")
    }

    public static func localValueCents(giftId: Int64, number: Int32) -> Int64 {
        return 300 + (Int64(number) &* 37 &+ abs(giftId % 991)) % 4700
    }

    public static func craftPermille(giftId: Int64, number: Int32) -> Int32 {
        return 150 + Int32((Int64(number) &* 31 &+ abs(giftId % 997)) % 150)
    }

    public static func nftReferenceId(giftId: Int64, number: Int32) -> Int32 {
        let value = (Int64(number) &* 31 &+ abs(giftId % 1_000_003)) % 150_000
        return Int32.max - 100_001 - Int32(value)
    }

    public static func nft(forReferenceId id: Int32) -> Nft? {
        return allNfts.first(where: { nftReferenceId(giftId: $0.giftId, number: $0.number) == id })
    }

    public static func isNftTaken(giftId: Int64, number: Int32) -> Bool {
        let taken = UserDefaults.standard.stringArray(forKey: "localMods.takenNfts") ?? []
        return taken.contains("\(giftId):\(number)")
    }

    public static func markNftTaken(giftId: Int64, number: Int32) {
        var taken = UserDefaults.standard.stringArray(forKey: "localMods.takenNfts") ?? []
        let key = "\(giftId):\(number)"
        if !taken.contains(key) {
            taken.append(key)
            UserDefaults.standard.set(taken, forKey: "localMods.takenNfts")
        }
    }

    public static func rememberSlug(_ slug: String, giftId: Int64, number: Int32) {
        var map = UserDefaults.standard.dictionary(forKey: "localMods.slugs") as? [String: String] ?? [:]
        map[slug] = "\(giftId):\(number)"
        UserDefaults.standard.set(map, forKey: "localMods.slugs")
    }

    public static func nft(forSlug slug: String) -> Nft? {
        if slug.hasPrefix("localmod-") {
            let parts = slug.dropFirst("localmod-".count).split(separator: "-")
            if parts.count == 2, let giftId = Int64(parts[0]), let number = Int32(parts[1]) {
                return allNfts.first(where: { $0.giftId == giftId && $0.number == number })
            }
            return nil
        }
        let map = UserDefaults.standard.dictionary(forKey: "localMods.slugs") as? [String: String] ?? [:]
        guard let value = map[slug] else {
            return nil
        }
        let parts = value.split(separator: ":")
        if parts.count == 2, let giftId = Int64(parts[0]), let number = Int32(parts[1]) {
            return allNfts.first(where: { $0.giftId == giftId && $0.number == number })
        }
        return nil
    }

    public static func resetAll() {
        for key in [enabledKey, usernameKey, phoneKey, starsKey, giftsKey, transactionsKey, topUpKey, nftsKey, "localMods.takenNfts", "localMods.slugs", "localMods.hiddenNfts", "localMods.values"] {
            UserDefaults.standard.removeObject(forKey: key)
        }
        notifyChanged()
    }

    public static func addNfts(_ list: [Nft]) {
        for nft in list {
            markNftTaken(giftId: nft.giftId, number: nft.number)
        }
        saveNfts(list + allNfts)
    }

    public static func removeNft(giftId: Int64, number: Int32) {
        var all = allNfts
        if let index = all.firstIndex(where: { $0.giftId == giftId && $0.number == number }) {
            all.remove(at: index)
            saveNfts(all)
        }
    }
}
