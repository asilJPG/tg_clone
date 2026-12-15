import Foundation
import UIKit
import TelegramCore
import AccountContext
import SwiftSignalKit

private func topController() -> UIViewController? {
    var top = UIApplication.shared.connectedScenes
        .compactMap { $0 as? UIWindowScene }
        .flatMap { $0.windows }
        .first(where: { $0.isKeyWindow })?.rootViewController
    while let presented = top?.presentedViewController {
        top = presented
    }
    return top
}

private func attributeName(_ attribute: StarGift.UniqueGift.Attribute) -> String {
    switch attribute {
    case let .model(name, _, _, _):
        return name
    case let .pattern(name, _, _):
        return name
    case let .backdrop(name, _, _, _, _, _, _):
        return name
    case .originalInfo:
        return ""
    }
}

private func pickAttribute(title: String, names: [String], completion: @escaping (Int) -> Void) {
    guard let host = topController() else {
        return
    }
    let sheet = UIAlertController(title: title, message: nil, preferredStyle: .actionSheet)
    for (index, name) in names.enumerated().prefix(80) {
        sheet.addAction(UIAlertAction(title: name, style: .default, handler: { _ in
            completion(index)
        }))
    }
    sheet.addAction(UIAlertAction(title: "Отмена", style: .cancel, handler: nil))
    sheet.popoverPresentationController?.sourceView = host.view
    sheet.popoverPresentationController?.sourceRect = CGRect(x: host.view.bounds.midX, y: host.view.bounds.midY, width: 1, height: 1)
    host.present(sheet, animated: true)
}

private func askText(title: String, message: String?, placeholder: String, keyboard: UIKeyboardType, completion: @escaping (String) -> Void) {
    guard let host = topController() else {
        return
    }
    let alert = UIAlertController(title: title, message: message, preferredStyle: .alert)
    alert.addTextField { field in
        field.placeholder = placeholder
        field.keyboardType = keyboard
    }
    alert.addAction(UIAlertAction(title: "Готово", style: .default, handler: { _ in
        completion(alert.textFields?.first?.text ?? "")
    }))
    alert.addAction(UIAlertAction(title: "Отмена", style: .cancel, handler: nil))
    host.present(alert, animated: true)
}

private func loadAttributes(context: AccountContext, giftId: Int64, completion: @escaping ([StarGift.UniqueGift.Attribute], [StarGift.UniqueGift.Attribute], [StarGift.UniqueGift.Attribute]) -> Void) {
    let _ = (context.engine.payments.getStarGiftUpgradeAttributes(giftId: giftId)
    |> take(1)
    |> deliverOnMainQueue).start(next: { attributes in
        var models: [StarGift.UniqueGift.Attribute] = []
        var patterns: [StarGift.UniqueGift.Attribute] = []
        var backdrops: [StarGift.UniqueGift.Attribute] = []
        for attribute in attributes ?? [] {
            switch attribute {
            case .model:
                models.append(attribute)
            case .pattern:
                patterns.append(attribute)
            case .backdrop:
                backdrops.append(attribute)
            case .originalInfo:
                break
            }
        }
        completion(models, patterns, backdrops)
    })
}

private final class LocalNftListController: UITableViewController {
    private let context: AccountContext
    private var upgradable: [StarGift.Gift] = []
    private var nfts: [LocalMods.Nft] = []
    private var titles: [Int64: String] = [:]
    
    init(context: AccountContext) {
        self.context = context
        super.init(style: .insetGrouped)
    }
    
    required init?(coder: NSCoder) {
        preconditionFailure()
    }
    
    override func viewDidLoad() {
        super.viewDidLoad()
        self.title = "Мои NFT"
        self.navigationItem.rightBarButtonItem = UIBarButtonItem(barButtonSystemItem: .done, target: self, action: #selector(self.doneTapped))
        self.nfts = LocalMods.allNfts
        let _ = (self.context.engine.payments.cachedStarGifts()
        |> take(1)
        |> deliverOnMainQueue).start(next: { [weak self] list in
            guard let self else {
                return
            }
            var items: [StarGift.Gift] = []
            for item in list ?? [] {
                if case let .generic(gift) = item, gift.upgradeStars != nil {
                    items.append(gift)
                    self.titles[gift.id] = gift.title ?? "Gift \(gift.id)"
                }
            }
            items.sort { $0.price < $1.price }
            self.upgradable = items
            self.tableView.reloadData()
        })
    }
    
    @objc private func doneTapped() {
        self.dismiss(animated: true)
    }
    
    override func numberOfSections(in tableView: UITableView) -> Int {
        return 2
    }
    
    override func tableView(_ tableView: UITableView, numberOfRowsInSection section: Int) -> Int {
        return section == 0 ? 2 : self.nfts.count
    }
    
    override func tableView(_ tableView: UITableView, titleForHeaderInSection section: Int) -> String? {
        return section == 0 ? "Выдача" : "Выданные (свайп влево = удалить)"
    }
    
    override func tableView(_ tableView: UITableView, cellForRowAt indexPath: IndexPath) -> UITableViewCell {
        let cell = UITableViewCell(style: .value1, reuseIdentifier: nil)
        if indexPath.section == 0 {
            cell.textLabel?.text = indexPath.row == 0 ? "Собрать NFT вручную (модель, фон, узор, номер)" : "Выдать пачкой (случайные)"
            cell.textLabel?.textColor = .systemBlue
        } else {
            let nft = self.nfts[indexPath.row]
            cell.textLabel?.text = "\(self.titles[nft.giftId] ?? "Gift \(nft.giftId)") #\(nft.number)"
        }
        return cell
    }
    
    override func tableView(_ tableView: UITableView, didSelectRowAt indexPath: IndexPath) {
        tableView.deselectRow(at: indexPath, animated: true)
        guard indexPath.section == 0 else {
            return
        }
        self.pickGift(bulk: indexPath.row == 1)
    }
    
    override func tableView(_ tableView: UITableView, trailingSwipeActionsConfigurationForRowAt indexPath: IndexPath) -> UISwipeActionsConfiguration? {
        guard indexPath.section == 1 else {
            return nil
        }
        let nft = self.nfts[indexPath.row]
        let action = UIContextualAction(style: .destructive, title: "Удалить") { [weak self] _, _, done in
            LocalMods.removeNft(giftId: nft.giftId, number: nft.number)
            self?.nfts = LocalMods.allNfts
            self?.tableView.reloadData()
            done(true)
        }
        return UISwipeActionsConfiguration(actions: [action])
    }
    
    private func pickGift(bulk: Bool) {
        let grid = localModsMakeGiftGrid(context: self.context, gifts: self.upgradable, onPick: { [weak self] gift in
            guard let self else {
                return
            }
            if bulk {
                self.navigationController?.popToRootViewController(animated: true)
                self.bulk(gift: gift)
            } else {
                let builder = localModsMakeNftBuilder(context: self.context, gift: gift, onDone: { [weak self] in
                    self?.reloadNfts()
                })
                self.navigationController?.pushViewController(builder, animated: true)
            }
        })
        self.navigationController?.pushViewController(grid, animated: true)
    }
    
    private func reloadNfts() {
        self.nfts = LocalMods.allNfts
        self.tableView.reloadData()
    }
    
    private func manual(gift: StarGift.Gift) {
        loadAttributes(context: self.context, giftId: gift.id, completion: { [weak self] models, patterns, backdrops in
            guard let self, !models.isEmpty, !patterns.isEmpty, !backdrops.isEmpty else {
                return
            }
            pickAttribute(title: "Модель", names: models.map(attributeName), completion: { model in
                pickAttribute(title: "Фон", names: backdrops.map(attributeName), completion: { backdrop in
                    pickAttribute(title: "Узор", names: patterns.map(attributeName), completion: { pattern in
                        askText(title: "Номер", message: "Например 666", placeholder: "Номер", keyboard: .numberPad, completion: { text in
                            let number = Int32(text.filter { $0.isNumber }) ?? Int32.random(in: 1 ... 99999)
                            LocalMods.addNfts([LocalMods.Nft(giftId: gift.id, model: model, pattern: pattern, backdrop: backdrop, number: max(number, 1))])
                            self.reloadNfts()
                        })
                    })
                })
            })
        })
    }
    
    private func bulk(gift: StarGift.Gift) {
        loadAttributes(context: self.context, giftId: gift.id, completion: { [weak self] models, patterns, backdrops in
            guard let self, !models.isEmpty, !patterns.isEmpty, !backdrops.isEmpty else {
                return
            }
            askText(title: "Сколько штук (1–60)", message: nil, placeholder: "Количество", keyboard: .numberPad, completion: { text in
                let count = min(max(Int(text.filter { $0.isNumber }) ?? 1, 1), 60)
                var list: [LocalMods.Nft] = []
                for _ in 0 ..< count {
                    list.append(LocalMods.Nft(
                        giftId: gift.id,
                        model: Int.random(in: 0 ..< models.count),
                        pattern: Int.random(in: 0 ..< patterns.count),
                        backdrop: Int.random(in: 0 ..< backdrops.count),
                        number: Int32.random(in: 1 ... 99999)
                    ))
                }
                LocalMods.addNfts(list)
                self.reloadNfts()
            })
        })
    }
}

func presentLocalNftList(context: AccountContext) {
    guard let host = topController() else {
        return
    }
    host.present(UINavigationController(rootViewController: LocalNftListController(context: context)), animated: true)
}
