import Foundation
import UIKit
import TelegramCore
import AccountContext
import SwiftSignalKit

private final class LocalModsPanelController: UITableViewController, UITextFieldDelegate {
    private enum Section: Int, CaseIterable {
        case main
        case privacy
        case profile
        case wallet
        case collection
        case reset
    }

    private let context: AccountContext
    private var username = LocalMods.rawUsername
    private var phone = LocalMods.rawPhone
    private var stars = LocalMods.rawStars

    init(context: AccountContext) {
        self.context = context
        super.init(style: .insetGrouped)
    }

    required init?(coder: NSCoder) {
        fatalError("init(coder:) has not been implemented")
    }

    override func viewDidLoad() {
        super.viewDidLoad()
        self.title = "Локальные моды"
        self.navigationItem.rightBarButtonItem = UIBarButtonItem(barButtonSystemItem: .done, target: self, action: #selector(self.donePressed))
        self.tableView.keyboardDismissMode = .interactive
    }

    override func viewWillAppear(_ animated: Bool) {
        super.viewWillAppear(animated)
        self.stars = LocalMods.rawStars
        self.tableView.reloadData()
    }

    @objc private func donePressed() {
        self.view.endEditing(true)
        self.dismiss(animated: true)
    }

    private func persist() {
        LocalMods.save(username: self.username, phone: self.phone, stars: self.stars)
    }

    override func numberOfSections(in tableView: UITableView) -> Int {
        return Section.allCases.count
    }

    override func tableView(_ tableView: UITableView, titleForHeaderInSection section: Int) -> String? {
        switch Section(rawValue: section)! {
        case .main:
            return nil
        case .privacy:
            return "Приватность"
        case .profile:
            return "Профиль"
        case .wallet:
            return "Кошелёк"
        case .collection:
            return "Подарки и NFT"
        case .reset:
            return "Сброс"
        }
    }

    override func tableView(_ tableView: UITableView, titleForFooterInSection section: Int) -> String? {
        switch Section(rawValue: section)! {
        case .main:
            return "Всё это видно только на этом телефоне. Сервер и другие люди ничего не видят."
        case .privacy:
            return "Режим призрака: вы офлайн, «был(а) в сети» не меняется, не уходят отметки о прочтении, прослушивании голосовых и просмотре сторис. Когда вы отправите сообщение, вы снова видны, пока не закроете приложение. «Скрывать печатает» включается отдельно. Удалённые и изменённые сообщения хранятся только на этом телефоне. Эти переключатели работают сами по себе, без «Моды включены»."
        case .profile:
            return "Изменения сохраняются сразу. Если поле пустое, показывается настоящее значение."
        case .wallet:
            return "Локальное пополнение: любая покупка Stars зачисляется бесплатно, только на этом телефоне."
        default:
            return nil
        }
    }

    override func tableView(_ tableView: UITableView, numberOfRowsInSection section: Int) -> Int {
        switch Section(rawValue: section)! {
        case .main:
            return 1
        case .privacy:
            return 4
        case .profile:
            return 3
        case .wallet:
            return 2
        case .collection:
            return 3
        case .reset:
            return 4
        }
    }

    private func textFieldCell(title: String, placeholder: String, text: String, keyboard: UIKeyboardType, tag: Int) -> UITableViewCell {
        let cell = UITableViewCell(style: .default, reuseIdentifier: nil)
        cell.selectionStyle = .none
        let label = UILabel()
        label.text = title
        label.translatesAutoresizingMaskIntoConstraints = false
        let field = UITextField()
        field.placeholder = placeholder
        field.text = text
        field.keyboardType = keyboard
        field.autocapitalizationType = .none
        field.autocorrectionType = .no
        field.textAlignment = .right
        field.tag = tag
        field.delegate = self
        field.translatesAutoresizingMaskIntoConstraints = false
        field.addTarget(self, action: #selector(self.textChanged(_:)), for: .editingChanged)
        cell.contentView.addSubview(label)
        cell.contentView.addSubview(field)
        NSLayoutConstraint.activate([
            label.leadingAnchor.constraint(equalTo: cell.contentView.layoutMarginsGuide.leadingAnchor),
            label.centerYAnchor.constraint(equalTo: cell.contentView.centerYAnchor),
            label.widthAnchor.constraint(equalToConstant: 96.0),
            field.leadingAnchor.constraint(equalTo: label.trailingAnchor, constant: 8.0),
            field.trailingAnchor.constraint(equalTo: cell.contentView.layoutMarginsGuide.trailingAnchor),
            field.topAnchor.constraint(equalTo: cell.contentView.topAnchor, constant: 12.0),
            field.bottomAnchor.constraint(equalTo: cell.contentView.bottomAnchor, constant: -12.0)
        ])
        return cell
    }

    private func switchCell(title: String, isOn: Bool, tag: Int) -> UITableViewCell {
        let cell = UITableViewCell(style: .default, reuseIdentifier: nil)
        cell.selectionStyle = .none
        cell.textLabel?.text = title
        let toggle = UISwitch()
        toggle.isOn = isOn
        toggle.tag = tag
        toggle.addTarget(self, action: #selector(self.switchChanged(_:)), for: .valueChanged)
        cell.accessoryView = toggle
        return cell
    }

    private func disclosureCell(title: String, detail: String?, destructive: Bool = false) -> UITableViewCell {
        let cell = UITableViewCell(style: .value1, reuseIdentifier: nil)
        cell.textLabel?.text = title
        cell.detailTextLabel?.text = detail
        if destructive {
            cell.textLabel?.textColor = .systemRed
        } else {
            cell.accessoryType = .disclosureIndicator
        }
        return cell
    }

    override func tableView(_ tableView: UITableView, cellForRowAt indexPath: IndexPath) -> UITableViewCell {
        switch Section(rawValue: indexPath.section)! {
        case .main:
            return self.switchCell(title: "Моды включены", isOn: LocalMods.enabled, tag: 1)
        case .privacy:
            switch indexPath.row {
            case 0:
                return self.switchCell(title: "Режим призрака", isOn: LocalMods.rawGhostMode, tag: 3)
            case 1:
                return self.switchCell(title: "Скрывать «печатает»", isOn: LocalMods.rawHideTyping, tag: 4)
            case 2:
                return self.switchCell(title: "Сохранять удалённые 🗑", isOn: LocalMods.rawSaveDeleted, tag: 5)
            default:
                return self.switchCell(title: "История правок ✏️", isOn: LocalMods.rawEditHistory, tag: 6)
            }
        case .profile:
            switch indexPath.row {
            case 0:
                return self.textFieldCell(title: "Username", placeholder: "без @", text: self.username, keyboard: .default, tag: 10)
            case 1:
                return self.textFieldCell(title: "Телефон", placeholder: "998901234567", text: self.phone, keyboard: .phonePad, tag: 11)
            default:
                return self.textFieldCell(title: "Stars", placeholder: "баланс", text: self.stars, keyboard: .numberPad, tag: 12)
            }
        case .wallet:
            if indexPath.row == 0 {
                return self.switchCell(title: "Локальное пополнение", isOn: LocalMods.topUpEnabled, tag: 2)
            }
            return self.disclosureCell(title: "Добавить Stars быстро", detail: nil)
        case .collection:
            switch indexPath.row {
            case 0:
                return self.disclosureCell(title: "Подарки", detail: "\(LocalMods.rawGifts.values.reduce(0, +)) шт.")
            case 1:
                return self.disclosureCell(title: "NFT", detail: "\(LocalMods.allNfts.count) шт.")
            default:
                return self.disclosureCell(title: "Крафт-модели", detail: nil)
            }
        case .reset:
            switch indexPath.row {
            case 0:
                return self.disclosureCell(title: "Очистить историю транзакций", detail: nil, destructive: true)
            case 1:
                return self.disclosureCell(title: "Убрать все подарки", detail: nil, destructive: true)
            case 2:
                return self.disclosureCell(title: "Убрать все NFT", detail: nil, destructive: true)
            default:
                return self.disclosureCell(title: "Сбросить всё до нуля", detail: nil, destructive: true)
            }
        }
    }

    override func tableView(_ tableView: UITableView, didSelectRowAt indexPath: IndexPath) {
        tableView.deselectRow(at: indexPath, animated: true)
        self.view.endEditing(true)
        switch Section(rawValue: indexPath.section)! {
        case .main, .privacy, .profile:
            break
        case .wallet:
            if indexPath.row == 1 {
                self.presentQuickStars()
            }
        case .collection:
            switch indexPath.row {
            case 0:
                LocalMods.enabled = true
                presentLocalGiftsPicker(context: self.context)
            case 1:
                LocalMods.enabled = true
                presentLocalNftList(context: self.context)
            default:
                presentLocalCraftModels(context: self.context)
            }
        case .reset:
            switch indexPath.row {
            case 0:
                self.confirm("Очистить историю транзакций?") {
                    LocalMods.clearTransactions()
                }
            case 1:
                self.confirm("Убрать все локальные подарки?") {
                    LocalMods.clearGifts()
                }
            case 2:
                self.confirm("Убрать все локальные NFT?") {
                    LocalMods.saveNfts([])
                }
            default:
                self.confirm("Сбросить все моды до нуля? Username, телефон, Stars, подарки, NFT и история будут удалены, аккаунт вернётся к настоящему виду.") { [weak self] in
                    LocalMods.resetAll()
                    self?.username = ""
                    self?.phone = ""
                    self?.stars = ""
                    self?.context.starsContext?.load(force: true)
                }
            }
        }
    }

    private func presentQuickStars() {
        let sheet = UIAlertController(title: "Добавить Stars", message: "Зачислится локально", preferredStyle: .actionSheet)
        for amount in [Int64(1_000), 10_000, 100_000, 1_000_000] {
            sheet.addAction(UIAlertAction(title: "+ \(amount)", style: .default, handler: { [weak self] _ in
                LocalMods.enabled = true
                LocalMods.addLocalTopUp(stars: amount)
                self?.stars = LocalMods.rawStars
                self?.tableView.reloadData()
            }))
        }
        sheet.addAction(UIAlertAction(title: "Отмена", style: .cancel, handler: nil))
        sheet.popoverPresentationController?.sourceView = self.view
        sheet.popoverPresentationController?.sourceRect = CGRect(x: self.view.bounds.midX, y: self.view.bounds.midY, width: 1.0, height: 1.0)
        self.present(sheet, animated: true)
    }

    private func confirm(_ title: String, action: @escaping () -> Void) {
        let alert = UIAlertController(title: title, message: nil, preferredStyle: .alert)
        alert.addAction(UIAlertAction(title: "Да", style: .destructive, handler: { [weak self] _ in
            action()
            self?.tableView.reloadData()
        }))
        alert.addAction(UIAlertAction(title: "Отмена", style: .cancel, handler: nil))
        self.present(alert, animated: true)
    }

    @objc private func switchChanged(_ toggle: UISwitch) {
        if toggle.tag == 1 {
            LocalMods.enabled = toggle.isOn
            if toggle.isOn {
                self.persist()
            }
        } else if toggle.tag == 2 {
            LocalMods.topUpEnabled = toggle.isOn
        } else {
            switch toggle.tag {
            case 3:
                LocalMods.rawGhostMode = toggle.isOn
            case 4:
                LocalMods.rawHideTyping = toggle.isOn
            case 5:
                LocalMods.rawSaveDeleted = toggle.isOn
            default:
                LocalMods.rawEditHistory = toggle.isOn
            }
        }
    }

    @objc private func textChanged(_ field: UITextField) {
        let value = field.text ?? ""
        switch field.tag {
        case 10:
            self.username = value
        case 11:
            self.phone = value
        default:
            self.stars = value
        }
        self.persist()
    }
}

func presentLocalModsPanel(context: AccountContext) {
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
    host.present(UINavigationController(rootViewController: LocalModsPanelController(context: context)), animated: true)
}
