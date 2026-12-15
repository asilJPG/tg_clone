import Foundation
import Postbox
import SwiftSignalKit

public extension LocalMods {
    static func isLocalReference(_ reference: StarGiftReference?) -> Bool {
        guard enabled, let reference, case let .message(messageId) = reference else {
            return false
        }
        return messageId.namespace == Namespaces.Message.Cloud && messageId.id > Int32.max - 300000
    }

    static func removeLocalGift(_ gift: StarGift) {
        switch gift {
        case let .unique(unique):
            removeNft(giftId: unique.giftId, number: unique.number)
        case let .generic(generic):
            let count = rawGifts[String(generic.id)] ?? 0
            setGiftCount(id: generic.id, count: count - 1)
        }
    }
}

public func localModsPostGiftCard(account: Account, peerId: PeerId, gift: StarGift) -> Signal<Never, NoError> {
    return account.postbox.transaction { transaction -> Void in
        let action: TelegramMediaActionType
        switch gift {
        case .generic:
            action = .starGift(gift: gift, convertStars: nil, text: nil, entities: nil, nameHidden: false, savedToProfile: false, converted: false, upgraded: false, canUpgrade: false, upgradeStars: nil, isRefunded: false, isPrepaidUpgrade: false, upgradeMessageId: nil, peerId: peerId, senderId: account.peerId, savedId: nil, prepaidUpgradeHash: nil, giftMessageId: nil, upgradeSeparate: false, isAuctionAcquired: false, toPeerId: peerId, number: nil)
        case .unique:
            action = .starGiftUnique(gift: gift, isUpgrade: false, isTransferred: true, savedToProfile: false, canExportDate: nil, transferStars: nil, isRefunded: false, isPrepaidUpgrade: false, peerId: peerId, senderId: account.peerId, savedId: nil, resaleAmount: nil, canTransferDate: nil, canResaleDate: nil, dropOriginalDetailsStars: nil, assigned: false, fromOffer: false, canCraftAt: nil, isCrafted: false, text: nil, entities: nil, nameHidden: false)
        }
        let message = StoreMessage(id: .Partial(peerId, Namespaces.Message.Local), customStableId: nil, globallyUniqueId: nil, groupingKey: nil, threadId: nil, timestamp: Int32(Date().timeIntervalSince1970), flags: [], tags: [], globalTags: [], localTags: [], forwardInfo: nil, authorId: account.peerId, text: "", attributes: [], media: [TelegramMediaAction(action: action)])
        let _ = transaction.addMessages([message], location: .UpperHistoryBlock)
    }
    |> ignoreValues
}

public func localModsAddPurchasedNft(account: Account, gift: StarGift.UniqueGift) -> Signal<Never, NoError> {
    return _internal_getStarGiftUpgradeAttributes(account: account, giftId: gift.giftId)
    |> take(1)
    |> mapToSignal { attributes -> Signal<Never, NoError> in
        var models: [String] = []
        var patterns: [String] = []
        var backdrops: [String] = []
        for attribute in attributes ?? [] {
            switch attribute {
            case let .model(name, _, _, _):
                models.append(name)
            case let .pattern(name, _, _):
                patterns.append(name)
            case let .backdrop(name, _, _, _, _, _, _):
                backdrops.append(name)
            case .originalInfo:
                break
            }
        }
        var modelIndex = 0
        var patternIndex = 0
        var backdropIndex = 0
        for attribute in gift.attributes {
            switch attribute {
            case let .model(name, _, _, _):
                modelIndex = models.firstIndex(of: name) ?? 0
            case let .pattern(name, _, _):
                patternIndex = patterns.firstIndex(of: name) ?? 0
            case let .backdrop(name, _, _, _, _, _, _):
                backdropIndex = backdrops.firstIndex(of: name) ?? 0
            case .originalInfo:
                break
            }
        }
        LocalMods.addNfts([LocalMods.Nft(giftId: gift.giftId, model: modelIndex, pattern: patternIndex, backdrop: backdropIndex, number: gift.number)])
        return .complete()
    }
}

public func localModsCleanupFakeCards(account: Account) {
    let key = "localMods.cleanedFakeCardsV1"
    if UserDefaults.standard.bool(forKey: key) {
        return
    }
    UserDefaults.standard.set(true, forKey: key)
    let _ = (account.postbox.transaction { transaction -> Void in
        for peerId in transaction.chatListGetAllPeerIds() {
            transaction.deleteMessagesInRange(peerId: peerId, namespace: Namespaces.Message.Cloud, minId: Int32.max - 1_100_000, maxId: Int32.max, forEachMedia: nil)
        }
    }).start()
}
