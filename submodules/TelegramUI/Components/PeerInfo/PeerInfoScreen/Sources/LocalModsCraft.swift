import Foundation
import UIKit
import TelegramCore
import AccountContext
import SwiftSignalKit

private final class LocalCraftModelsController: UITableViewController {
    private struct Row {
        var title: String
        var giftId: Int64
        var crafted: [String]
        var total: Int
    }

    private let context: AccountContext
    private var gifts: [StarGift.Gift] = []
    private var rows: [Row] = []
    private var checked = 0
    private var finished = false
    private let disposable = MetaDisposable()

    init(context: AccountContext) {
        self.context = context
        super.init(style: .insetGrouped)
    }

    required init?(coder: NSCoder) {
        fatalError("init(coder:) has not been implemented")
    }

    deinit {
        self.disposable.dispose()
    }

    override func viewDidLoad() {
        super.viewDidLoad()
        self.title = "Крафт-модели"
        self.navigationItem.leftBarButtonItem = UIBarButtonItem(barButtonSystemItem: .close, target: self, action: #selector(self.closePressed))
        self.navigationItem.rightBarButtonItem = UIBarButtonItem(title: "Скопировать", style: .plain, target: self, action: #selector(self.copyPressed))
        self.tableView.register(UITableViewCell.self, forCellReuseIdentifier: "cell")

        self.disposable.set((self.context.engine.payments.cachedStarGifts()
        |> take(1)
        |> deliverOnMainQueue).start(next: { [weak self] list in
            guard let self else {
                return
            }
            var gifts: [StarGift.Gift] = []
            for item in list ?? [] {
                if case let .generic(gift) = item, gift.upgradeStars != nil {
                    gifts.append(gift)
                }
            }
            self.gifts = gifts
            self.updateTitle()
            self.loadNext(0)
        }))
    }

    private func updateTitle() {
        if self.finished {
            self.navigationItem.prompt = "Готово: проверено \(self.gifts.count), с крафт-моделями \(self.rows.count)"
        } else {
            self.navigationItem.prompt = "Проверяю \(self.checked) из \(self.gifts.count)…"
        }
    }

    private func loadNext(_ index: Int) {
        guard index < self.gifts.count else {
            self.finished = true
            self.updateTitle()
            self.tableView.reloadData()
            return
        }
        let gift = self.gifts[index]
        self.disposable.set((self.context.engine.payments.getStarGiftUpgradeAttributes(giftId: gift.id)
        |> take(1)
        |> deliverOnMainQueue).start(next: { [weak self] attributes in
            guard let self else {
                return
            }
            var crafted: [String] = []
            var total = 0
            for attribute in attributes ?? [] {
                if case let .model(name, _, _, isCrafted) = attribute {
                    total += 1
                    if isCrafted {
                        crafted.append(name)
                    }
                }
            }
            if !crafted.isEmpty {
                self.rows.append(Row(title: gift.title ?? "Gift \(gift.id)", giftId: gift.id, crafted: crafted, total: total))
                self.tableView.reloadData()
            }
            self.checked = index + 1
            self.updateTitle()
            self.loadNext(index + 1)
        }))
    }

    private func report() -> String {
        var text = "Подарки с крафт-моделями (выпадают только из крафта): \(self.rows.count) из \(self.gifts.count) проверенных\n\n"
        for row in self.rows {
            text += "\(row.title) [\(row.giftId)] — крафт-моделей \(row.crafted.count) из \(row.total): \(row.crafted.joined(separator: ", "))\n"
        }
        return text
    }

    @objc private func closePressed() {
        self.dismiss(animated: true)
    }

    @objc private func copyPressed() {
        UIPasteboard.general.string = self.report()
        let alert = UIAlertController(title: "Скопировано", message: "Список в буфере обмена, можно вставить в чат.", preferredStyle: .alert)
        alert.addAction(UIAlertAction(title: "OK", style: .default, handler: nil))
        self.present(alert, animated: true)
    }

    override func numberOfSections(in tableView: UITableView) -> Int {
        return 1
    }

    override func tableView(_ tableView: UITableView, numberOfRowsInSection section: Int) -> Int {
        return self.rows.count
    }

    override func tableView(_ tableView: UITableView, cellForRowAt indexPath: IndexPath) -> UITableViewCell {
        let cell = tableView.dequeueReusableCell(withIdentifier: "cell", for: indexPath)
        let row = self.rows[indexPath.row]
        var content = UIListContentConfiguration.subtitleCell()
        content.text = "\(row.title) · крафт-моделей: \(row.crafted.count) из \(row.total)"
        content.secondaryText = row.crafted.joined(separator: ", ")
        content.secondaryTextProperties.numberOfLines = 0
        cell.contentConfiguration = content
        return cell
    }
}

func presentLocalCraftModels(context: AccountContext) {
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
    host.present(UINavigationController(rootViewController: LocalCraftModelsController(context: context)), animated: true)
}
