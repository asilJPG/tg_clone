import Foundation
import Postbox
import SwiftSignalKit

// Privacy mods: ghost mode, hidden typing, kept deleted messages, edit history.
// Each has its own switch and works without the main "mods enabled" switch.
// Everything here only stops requests from being sent or changes what is stored on
// this phone. Nothing new is sent to the server.

private let localModsGhostRevealedValue = Atomic<Bool>(value: false)
private let localModsGhostRevealPipe = ValuePipe<Void>()

private let localModsDeletedMark = "🗑 удалено"
private let localModsEditMark = "\n\n✏️ было: "

public extension LocalMods {
    private static let ghostKey = "localMods.ghost"
    private static let hideTypingKey = "localMods.hideTyping"
    private static let saveDeletedKey = "localMods.saveDeleted"
    private static let editHistoryKey = "localMods.editHistory"

    static var rawGhostMode: Bool {
        get {
            return UserDefaults.standard.bool(forKey: ghostKey)
        }
        set {
            UserDefaults.standard.set(newValue, forKey: ghostKey)
            if !newValue {
                // Turned off: show the account as it really is again.
                let _ = localModsGhostRevealedValue.swap(false)
                localModsGhostRevealPipe.putNext(Void())
            }
        }
    }

    static var rawHideTyping: Bool {
        get {
            return UserDefaults.standard.bool(forKey: hideTypingKey)
        }
        set {
            UserDefaults.standard.set(newValue, forKey: hideTypingKey)
        }
    }

    static var rawSaveDeleted: Bool {
        get {
            return UserDefaults.standard.bool(forKey: saveDeletedKey)
        }
        set {
            UserDefaults.standard.set(newValue, forKey: saveDeletedKey)
        }
    }

    static var rawEditHistory: Bool {
        get {
            return UserDefaults.standard.bool(forKey: editHistoryKey)
        }
        set {
            UserDefaults.standard.set(newValue, forKey: editHistoryKey)
        }
    }

    /// Ghost mode: stay offline, keep the old "last seen", send no read receipts,
    /// no "listened" marks and no story views until a message is sent.
    static var ghostMode: Bool {
        return rawGhostMode
    }

    /// Set once a message is sent while ghost mode is on; cleared when the app goes offline.
    static var ghostRevealed: Bool {
        return localModsGhostRevealedValue.with { $0 }
    }

    /// True while ghost mode hides activity (on, and nothing sent yet in this session).
    static var ghostHides: Bool {
        return ghostMode && !ghostRevealed
    }

    static var hideTyping: Bool {
        return rawHideTyping
    }

    static var saveDeleted: Bool {
        return rawSaveDeleted
    }

    static var editHistory: Bool {
        return rawEditHistory
    }
}

func localModsGhostRevealSignal() -> Signal<Void, NoError> {
    return localModsGhostRevealPipe.signal()
}

/// Called when a message is sent: from now on the account shows as online and reads are sent.
func localModsRevealGhost() {
    guard LocalMods.ghostMode else {
        return
    }
    if !localModsGhostRevealedValue.swap(true) {
        localModsGhostRevealPipe.putNext(Void())
    }
}

/// Called when the app goes offline: ghost mode hides activity again on the next start.
func localModsResetGhost() {
    let _ = localModsGhostRevealedValue.swap(false)
}

private func localModsStoreMessage(_ message: Message, text: String) -> StoreMessage {
    var storeForwardInfo: StoreMessageForwardInfo?
    if let forwardInfo = message.forwardInfo {
        storeForwardInfo = StoreMessageForwardInfo(forwardInfo)
    }
    return StoreMessage(id: message.id, customStableId: nil, globallyUniqueId: message.globallyUniqueId, groupingKey: message.groupingKey, threadId: message.threadId, timestamp: message.timestamp, flags: StoreMessageFlags(message.flags), tags: message.tags, globalTags: message.globalTags, localTags: message.localTags, forwardInfo: storeForwardInfo, authorId: message.author?.id, text: text, attributes: message.attributes, media: message.media)
}

/// Keeps an incoming message that the other side deleted and marks it with a trash icon.
/// Returns true when the message is kept, so the caller must not delete it.
func localModsKeepDeletedMessage(transaction: Transaction, id: MessageId) -> Bool {
    guard LocalMods.saveDeleted else {
        return false
    }
    guard id.namespace == Namespaces.Message.Cloud, id.peerId.namespace != Namespaces.Peer.SecretChat else {
        return false
    }
    guard let message = transaction.getMessage(id), message.flags.contains(.Incoming) else {
        return false
    }
    if message.text.hasSuffix(localModsDeletedMark) {
        return true
    }
    let text = message.text.isEmpty ? localModsDeletedMark : message.text + "\n\n" + localModsDeletedMark
    transaction.updateMessage(id, update: { current in
        return .update(localModsStoreMessage(current, text: text))
    })
    return true
}

/// Adds the earlier text of an edited incoming message under the new text.
/// Entities keep working because only text after the new text is added.
func localModsMessageWithEditHistory(previous: Message, updated: StoreMessage) -> StoreMessage {
    guard LocalMods.editHistory, previous.flags.contains(.Incoming), updated.flags.contains(.Incoming) else {
        return updated
    }
    let previousText: String
    let previousHistory: String
    if let range = previous.text.range(of: localModsEditMark) {
        previousText = String(previous.text[previous.text.startIndex ..< range.lowerBound])
        previousHistory = String(previous.text[range.lowerBound...])
    } else {
        previousText = previous.text
        previousHistory = ""
    }
    if previousText == updated.text {
        if previousHistory.isEmpty {
            return updated
        }
        return localModsStoreMessage(updated, text: updated.text + previousHistory)
    }
    return localModsStoreMessage(updated, text: updated.text + localModsEditMark + previousText + previousHistory)
}

private func localModsStoreMessage(_ message: StoreMessage, text: String) -> StoreMessage {
    return StoreMessage(id: message.id, customStableId: message.customStableId, globallyUniqueId: message.globallyUniqueId, groupingKey: message.groupingKey, threadId: message.threadId, timestamp: message.timestamp, flags: message.flags, tags: message.tags, globalTags: message.globalTags, localTags: message.localTags, forwardInfo: message.forwardInfo, authorId: message.authorId, text: text, attributes: message.attributes, media: message.media)
}
