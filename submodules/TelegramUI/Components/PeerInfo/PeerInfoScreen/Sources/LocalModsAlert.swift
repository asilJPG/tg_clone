import Foundation
import UIKit
import TelegramCore
import AccountContext
import SwiftSignalKit

func presentLocalModsAlert(context: AccountContext) {
    presentLocalModsPanel(context: context)
}

private final class LocalGiftsPickerController: UITableViewController {
    private let items: [StarGift.Gift]
    
    init(items: [StarGift.Gift]) {
        self.items = items
        super.init(style: .plain)
    }
    
    required init?(coder: NSCoder) {
        preconditionFailure()
    }
    
    override func viewDidLoad() {
        super.viewDidLoad()
        self.title = "Подарки (тап = +1)"
        self.navigationItem.leftBarButtonItem = UIBarButtonItem(title: "Сброс", style: .plain, target: self, action: #selector(self.resetTapped))
        self.navigationItem.rightBarButtonItem = UIBarButtonItem(barButtonSystemItem: .done, target: self, action: #selector(self.doneTapped))
    }
    
    @objc private func resetTapped() {
        LocalMods.clearGifts()
        self.tableView.reloadData()
    }
    
    @objc private func doneTapped() {
        self.dismiss(animated: true)
    }
    
    override func tableView(_ tableView: UITableView, numberOfRowsInSection section: Int) -> Int {
        return self.items.count
    }
    
    override func tableView(_ tableView: UITableView, cellForRowAt indexPath: IndexPath) -> UITableViewCell {
        let cell = UITableViewCell(style: .value1, reuseIdentifier: nil)
        let gift = self.items[indexPath.row]
        let count = LocalMods.rawGifts[String(gift.id)] ?? 0
        cell.textLabel?.text = "\(gift.title ?? "Подарок \(gift.id)") · \(gift.price)★"
        cell.detailTextLabel?.text = count > 0 ? "×\(count)" : ""
        return cell
    }
    
    override func tableView(_ tableView: UITableView, didSelectRowAt indexPath: IndexPath) {
        let gift = self.items[indexPath.row]
        let count = LocalMods.rawGifts[String(gift.id)] ?? 0
        LocalMods.setGiftCount(id: gift.id, count: count + 1)
        tableView.reloadRows(at: [indexPath], with: .none)
        tableView.deselectRow(at: indexPath, animated: true)
    }
    
    override func tableView(_ tableView: UITableView, trailingSwipeActionsConfigurationForRowAt indexPath: IndexPath) -> UISwipeActionsConfiguration? {
        let gift = self.items[indexPath.row]
        let action = UIContextualAction(style: .destructive, title: "−1") { _, _, done in
            let count = LocalMods.rawGifts[String(gift.id)] ?? 0
            LocalMods.setGiftCount(id: gift.id, count: count - 1)
            tableView.reloadRows(at: [indexPath], with: .none)
            done(true)
        }
        return UISwipeActionsConfiguration(actions: [action])
    }
}

func presentLocalGiftsPicker(context: AccountContext) {
    var top = UIApplication.shared.connectedScenes
        .compactMap { $0 as? UIWindowScene }
        .flatMap { $0.windows }
        .first(where: { $0.isKeyWindow })?.rootViewController
    while let presented = top?.presentedViewController {
        top = presented
    }
    guard let host = top else {
        return
    }
    let _ = (context.engine.payments.cachedStarGifts()
    |> take(1)
    |> deliverOnMainQueue).start(next: { list in
        var items: [StarGift.Gift] = []
        for item in list ?? [] {
            if case let .generic(gift) = item {
                items.append(gift)
            }
        }
        items.sort { $0.price < $1.price }
        let controller = UINavigationController(rootViewController: localModsMakeGiftCountGrid(context: context, gifts: items))
        host.present(controller, animated: true)
    })
}
