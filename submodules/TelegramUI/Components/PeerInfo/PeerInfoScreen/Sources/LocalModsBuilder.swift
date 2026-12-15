import Foundation
import UIKit
import Display
import TelegramCore
import AccountContext
import SwiftSignalKit
import AnimatedStickerNode
import TelegramAnimatedStickerNode

private func localModsColor(_ value: Int32) -> UIColor {
    let rgb = UInt32(bitPattern: value)
    return UIColor(
        red: CGFloat((rgb >> 16) & 0xff) / 255.0,
        green: CGFloat((rgb >> 8) & 0xff) / 255.0,
        blue: CGFloat(rgb & 0xff) / 255.0,
        alpha: 1.0
    )
}

private final class LocalStickerView: UIView {
    private var node: DefaultAnimatedStickerNodeImpl?
    private let fetchDisposable = MetaDisposable()

    deinit {
        self.fetchDisposable.dispose()
    }

    func set(context: AccountContext, file: TelegramMediaFile?, size: CGSize, animated: Bool) {
        self.node?.view.removeFromSuperview()
        self.node = nil
        guard let file else {
            return
        }
        let node = DefaultAnimatedStickerNodeImpl()
        node.isUserInteractionEnabled = false
        self.addSubview(node.view)
        self.node = node
        let pathPrefix = context.engine.resources.shortLivedResourceCachePathPrefix(id: EngineMediaResource.Id(file.resource.id))
        node.setup(
            source: AnimatedStickerResourceSource(account: context.account, resource: file.resource, isVideo: file.isVideoSticker),
            width: Int(size.width * 2.0),
            height: Int(size.height * 2.0),
            playbackMode: animated ? .loop : .still(.start),
            mode: .direct(cachePathPrefix: pathPrefix)
        )
        node.visibility = true
        node.updateLayout(size: size)
        node.view.frame = CGRect(origin: .zero, size: size)
        if animated {
            node.playLoop()
        }
        self.fetchDisposable.set(freeMediaFileResourceInteractiveFetched(account: context.account, userLocation: .other, fileReference: .standalone(media: file), resource: file.resource).start())
    }
}

// MARK: - Gift grid

private final class LocalGiftCell: UICollectionViewCell {
    let sticker = LocalStickerView()
    let titleLabel = UILabel()
    let priceLabel = UILabel()

    override init(frame: CGRect) {
        super.init(frame: frame)
        self.contentView.backgroundColor = UIColor.secondarySystemGroupedBackground
        self.contentView.layer.cornerRadius = 14.0
        self.contentView.clipsToBounds = true
        self.contentView.addSubview(self.sticker)
        self.titleLabel.font = UIFont.systemFont(ofSize: 12.0, weight: .medium)
        self.titleLabel.textAlignment = .center
        self.titleLabel.adjustsFontSizeToFitWidth = true
        self.titleLabel.minimumScaleFactor = 0.7
        self.priceLabel.font = UIFont.systemFont(ofSize: 12.0, weight: .semibold)
        self.priceLabel.textColor = .systemBlue
        self.priceLabel.textAlignment = .center
        self.contentView.addSubview(self.titleLabel)
        self.contentView.addSubview(self.priceLabel)
    }

    required init?(coder: NSCoder) {
        preconditionFailure()
    }

    override func layoutSubviews() {
        super.layoutSubviews()
        let width = self.contentView.bounds.width
        let side = width - 24.0
        self.sticker.frame = CGRect(x: 12.0, y: 8.0, width: side, height: side)
        self.titleLabel.frame = CGRect(x: 4.0, y: 8.0 + side + 2.0, width: width - 8.0, height: 16.0)
        self.priceLabel.frame = CGRect(x: 4.0, y: 8.0 + side + 18.0, width: width - 8.0, height: 16.0)
    }
}

private final class LocalGiftGridController: UICollectionViewController, UISearchResultsUpdating {
    private let context: AccountContext
    private let allGifts: [StarGift.Gift]
    private var gifts: [StarGift.Gift]
    private let onPick: (StarGift.Gift) -> Void
    private let badge: ((StarGift.Gift) -> String?)?
    private let screenTitle: String
    private let modal: Bool

    init(context: AccountContext, gifts: [StarGift.Gift], title: String, badge: ((StarGift.Gift) -> String?)?, modal: Bool, onPick: @escaping (StarGift.Gift) -> Void) {
        self.context = context
        self.allGifts = gifts
        self.gifts = gifts
        self.onPick = onPick
        self.badge = badge
        self.screenTitle = title
        self.modal = modal
        let layout = UICollectionViewFlowLayout()
        layout.minimumInteritemSpacing = 10.0
        layout.minimumLineSpacing = 10.0
        layout.sectionInset = UIEdgeInsets(top: 12.0, left: 12.0, bottom: 24.0, right: 12.0)
        super.init(collectionViewLayout: layout)
    }

    required init?(coder: NSCoder) {
        preconditionFailure()
    }

    override func viewDidLoad() {
        super.viewDidLoad()
        self.title = self.screenTitle
        if self.modal {
            self.navigationItem.rightBarButtonItem = UIBarButtonItem(barButtonSystemItem: .done, target: self, action: #selector(self.donePressed))
            self.navigationItem.leftBarButtonItem = UIBarButtonItem(title: "Сброс", style: .plain, target: self, action: #selector(self.resetPressed))
        }
        self.collectionView.backgroundColor = UIColor.systemGroupedBackground
        self.collectionView.register(LocalGiftCell.self, forCellWithReuseIdentifier: "gift")
        let search = UISearchController(searchResultsController: nil)
        search.searchResultsUpdater = self
        search.obscuresBackgroundDuringPresentation = false
        self.navigationItem.searchController = search
        self.navigationItem.hidesSearchBarWhenScrolling = false
    }

    @objc private func donePressed() {
        self.dismiss(animated: true)
    }

    @objc private func resetPressed() {
        LocalMods.clearGifts()
        self.collectionView.reloadData()
    }

    func updateSearchResults(for searchController: UISearchController) {
        let query = (searchController.searchBar.text ?? "").lowercased()
        if query.isEmpty {
            self.gifts = self.allGifts
        } else {
            self.gifts = self.allGifts.filter { ($0.title ?? "").lowercased().contains(query) }
        }
        self.collectionView.reloadData()
    }

    override func collectionView(_ collectionView: UICollectionView, numberOfItemsInSection section: Int) -> Int {
        return self.gifts.count
    }

    override func collectionView(_ collectionView: UICollectionView, cellForItemAt indexPath: IndexPath) -> UICollectionViewCell {
        let cell = collectionView.dequeueReusableCell(withReuseIdentifier: "gift", for: indexPath) as! LocalGiftCell
        let gift = self.gifts[indexPath.item]
        cell.titleLabel.text = gift.title ?? "Gift"
        var priceText = "\(gift.price) ★"
        if let badge = self.badge?(gift) {
            priceText += " · \(badge)"
        }
        cell.priceLabel.text = priceText
        let side = (collectionView.bounds.width - 24.0 - 20.0) / 3.0 - 24.0
        cell.sticker.set(context: self.context, file: gift.file, size: CGSize(width: side, height: side), animated: false)
        return cell
    }

    func collectionView(_ collectionView: UICollectionView, layout collectionViewLayout: UICollectionViewLayout, sizeForItemAt indexPath: IndexPath) -> CGSize {
        let width = floor((collectionView.bounds.width - 24.0 - 20.0) / 3.0)
        return CGSize(width: width, height: width + 24.0)
    }

    override func collectionView(_ collectionView: UICollectionView, didSelectItemAt indexPath: IndexPath) {
        self.onPick(self.gifts[indexPath.item])
        if self.badge != nil {
            collectionView.reloadItems(at: [indexPath])
        }
    }
}

extension LocalGiftGridController: UICollectionViewDelegateFlowLayout {
}

// MARK: - Attribute chip row

private struct LocalChip {
    var title: String
    var file: TelegramMediaFile?
    var colors: (UIColor, UIColor)?
}

private final class LocalChipCell: UICollectionViewCell {
    let sticker = LocalStickerView()
    let swatch = CAGradientLayer()
    let label = UILabel()

    override init(frame: CGRect) {
        super.init(frame: frame)
        self.contentView.layer.cornerRadius = 12.0
        self.contentView.layer.borderWidth = 2.0
        self.contentView.clipsToBounds = true
        self.contentView.addSubview(self.sticker)
        self.swatch.cornerRadius = 20.0
        self.contentView.layer.addSublayer(self.swatch)
        self.label.font = UIFont.systemFont(ofSize: 10.0, weight: .medium)
        self.label.textAlignment = .center
        self.label.adjustsFontSizeToFitWidth = true
        self.label.minimumScaleFactor = 0.6
        self.contentView.addSubview(self.label)
    }

    required init?(coder: NSCoder) {
        preconditionFailure()
    }

    override func layoutSubviews() {
        super.layoutSubviews()
        let width = self.contentView.bounds.width
        self.sticker.frame = CGRect(x: 8.0, y: 6.0, width: width - 16.0, height: width - 16.0)
        self.swatch.frame = CGRect(x: 10.0, y: 8.0, width: width - 20.0, height: width - 20.0)
        self.label.frame = CGRect(x: 2.0, y: width - 6.0, width: width - 4.0, height: 14.0)
    }
}

private final class LocalChipRow: UIView, UICollectionViewDataSource, UICollectionViewDelegateFlowLayout {
    private let context: AccountContext
    private let collectionView: UICollectionView
    private let titleLabel = UILabel()
    var chips: [LocalChip] = []
    var selected = 0
    var onSelect: ((Int) -> Void)?

    init(context: AccountContext, title: String) {
        self.context = context
        let layout = UICollectionViewFlowLayout()
        layout.scrollDirection = .horizontal
        layout.minimumLineSpacing = 8.0
        layout.sectionInset = UIEdgeInsets(top: 0.0, left: 16.0, bottom: 0.0, right: 16.0)
        self.collectionView = UICollectionView(frame: .zero, collectionViewLayout: layout)
        super.init(frame: .zero)
        self.titleLabel.text = title.uppercased()
        self.titleLabel.font = UIFont.systemFont(ofSize: 12.0, weight: .semibold)
        self.titleLabel.textColor = .secondaryLabel
        self.addSubview(self.titleLabel)
        self.collectionView.backgroundColor = .clear
        self.collectionView.showsHorizontalScrollIndicator = false
        self.collectionView.dataSource = self
        self.collectionView.delegate = self
        self.collectionView.register(LocalChipCell.self, forCellWithReuseIdentifier: "chip")
        self.addSubview(self.collectionView)
    }

    required init?(coder: NSCoder) {
        preconditionFailure()
    }

    override func layoutSubviews() {
        super.layoutSubviews()
        self.titleLabel.frame = CGRect(x: 16.0, y: 0.0, width: self.bounds.width - 32.0, height: 18.0)
        self.collectionView.frame = CGRect(x: 0.0, y: 22.0, width: self.bounds.width, height: self.bounds.height - 22.0)
    }

    func reload() {
        self.collectionView.reloadData()
    }

    func collectionView(_ collectionView: UICollectionView, numberOfItemsInSection section: Int) -> Int {
        return self.chips.count
    }

    func collectionView(_ collectionView: UICollectionView, cellForItemAt indexPath: IndexPath) -> UICollectionViewCell {
        let cell = collectionView.dequeueReusableCell(withReuseIdentifier: "chip", for: indexPath) as! LocalChipCell
        let chip = self.chips[indexPath.item]
        cell.label.text = chip.title
        cell.label.textColor = .label
        cell.contentView.backgroundColor = UIColor.secondarySystemGroupedBackground
        cell.contentView.layer.borderColor = (indexPath.item == self.selected ? UIColor.systemBlue : UIColor.clear).cgColor
        if let colors = chip.colors {
            cell.swatch.isHidden = false
            cell.swatch.type = .radial
            cell.swatch.colors = [colors.0.cgColor, colors.1.cgColor]
            cell.swatch.startPoint = CGPoint(x: 0.5, y: 0.5)
            cell.swatch.endPoint = CGPoint(x: 1.0, y: 1.0)
            cell.sticker.set(context: self.context, file: nil, size: .zero, animated: false)
        } else {
            cell.swatch.isHidden = true
            let side: CGFloat = 64.0 - 16.0
            cell.sticker.set(context: self.context, file: chip.file, size: CGSize(width: side, height: side), animated: false)
        }
        return cell
    }

    func collectionView(_ collectionView: UICollectionView, layout collectionViewLayout: UICollectionViewLayout, sizeForItemAt indexPath: IndexPath) -> CGSize {
        return CGSize(width: 64.0, height: 84.0)
    }

    func collectionView(_ collectionView: UICollectionView, didSelectItemAt indexPath: IndexPath) {
        self.selected = indexPath.item
        collectionView.reloadData()
        self.onSelect?(indexPath.item)
    }
}

// MARK: - Builder

private final class LocalNftBuilderController: UIViewController, UITextFieldDelegate {
    private let context: AccountContext
    private let gift: StarGift.Gift
    private var models: [StarGift.UniqueGift.Attribute] = []
    private var patterns: [StarGift.UniqueGift.Attribute] = []
    private var backdrops: [StarGift.UniqueGift.Attribute] = []
    private let onDone: () -> Void

    private let scroll = UIScrollView()
    private let preview = UIView()
    private let gradient = CAGradientLayer()
    private let sticker = LocalStickerView()
    private let previewTitle = UILabel()
    private let previewSub = UILabel()
    private var modelRow: LocalChipRow!
    private var backdropRow: LocalChipRow!
    private var patternRow: LocalChipRow!
    private let numberField = UITextField()
    private let button = UIButton(type: .system)
    private let spinner = UIActivityIndicatorView(style: .large)

    init(context: AccountContext, gift: StarGift.Gift, onDone: @escaping () -> Void) {
        self.context = context
        self.gift = gift
        self.onDone = onDone
        super.init(nibName: nil, bundle: nil)
    }

    required init?(coder: NSCoder) {
        preconditionFailure()
    }

    override func viewDidLoad() {
        super.viewDidLoad()
        self.title = self.gift.title ?? "NFT"
        self.view.backgroundColor = UIColor.systemGroupedBackground
        self.scroll.alwaysBounceVertical = true
        self.scroll.keyboardDismissMode = .interactive
        self.view.addSubview(self.scroll)

        self.preview.layer.cornerRadius = 20.0
        self.preview.clipsToBounds = true
        self.preview.layer.addSublayer(self.gradient)
        self.preview.addSubview(self.sticker)
        self.previewTitle.font = UIFont.systemFont(ofSize: 20.0, weight: .bold)
        self.previewTitle.textColor = .white
        self.previewTitle.textAlignment = .center
        self.previewSub.font = UIFont.systemFont(ofSize: 14.0, weight: .medium)
        self.previewSub.textColor = UIColor.white.withAlphaComponent(0.75)
        self.previewSub.textAlignment = .center
        self.preview.addSubview(self.previewTitle)
        self.preview.addSubview(self.previewSub)
        self.scroll.addSubview(self.preview)

        self.modelRow = LocalChipRow(context: self.context, title: "Модель")
        self.backdropRow = LocalChipRow(context: self.context, title: "Фон")
        self.patternRow = LocalChipRow(context: self.context, title: "Узор")
        for row in [self.modelRow!, self.backdropRow!, self.patternRow!] {
            row.onSelect = { [weak self] _ in
                self?.updatePreview()
            }
            self.scroll.addSubview(row)
        }

        self.numberField.placeholder = "Номер, например 666"
        self.numberField.keyboardType = .numberPad
        self.numberField.borderStyle = .roundedRect
        self.numberField.delegate = self
        self.numberField.addTarget(self, action: #selector(self.numberChanged), for: .editingChanged)
        self.scroll.addSubview(self.numberField)

        self.button.setTitle("Выдать NFT", for: .normal)
        self.button.titleLabel?.font = UIFont.systemFont(ofSize: 17.0, weight: .semibold)
        self.button.backgroundColor = UIColor.systemBlue
        self.button.setTitleColor(.white, for: .normal)
        self.button.layer.cornerRadius = 14.0
        self.button.addTarget(self, action: #selector(self.givePressed), for: .touchUpInside)
        self.scroll.addSubview(self.button)

        self.spinner.center = self.view.center
        self.view.addSubview(self.spinner)
        self.spinner.startAnimating()
        self.scroll.isHidden = true

        let _ = (self.context.engine.payments.getStarGiftUpgradeAttributes(giftId: self.gift.id)
        |> take(1)
        |> deliverOnMainQueue).start(next: { [weak self] attributes in
            guard let self else {
                return
            }
            for attribute in attributes ?? [] {
                switch attribute {
                case .model:
                    self.models.append(attribute)
                case .pattern:
                    self.patterns.append(attribute)
                case .backdrop:
                    self.backdrops.append(attribute)
                case .originalInfo:
                    break
                }
            }
            self.spinner.stopAnimating()
            self.scroll.isHidden = false
            self.setupRows()
        })
    }

    private func setupRows() {
        self.modelRow.chips = self.models.map { attribute in
            if case let .model(name, file, _, _) = attribute {
                return LocalChip(title: name, file: file, colors: nil)
            }
            return LocalChip(title: "", file: nil, colors: nil)
        }
        self.patternRow.chips = self.patterns.map { attribute in
            if case let .pattern(name, file, _) = attribute {
                return LocalChip(title: name, file: file, colors: nil)
            }
            return LocalChip(title: "", file: nil, colors: nil)
        }
        self.backdropRow.chips = self.backdrops.map { attribute in
            if case let .backdrop(name, _, inner, outer, _, _, _) = attribute {
                return LocalChip(title: name, file: nil, colors: (localModsColor(inner), localModsColor(outer)))
            }
            return LocalChip(title: "", file: nil, colors: nil)
        }
        self.numberField.text = "\(Int32.random(in: 1 ... 99999))"
        self.modelRow.reload()
        self.patternRow.reload()
        self.backdropRow.reload()
        self.updatePreview()
        self.view.setNeedsLayout()
    }

    private var number: Int32 {
        return max(Int32((self.numberField.text ?? "").filter { $0.isNumber }.prefix(9)) ?? 1, 1)
    }

    @objc private func numberChanged() {
        self.updatePreview()
    }

    private func updatePreview() {
        guard !self.models.isEmpty, !self.backdrops.isEmpty else {
            return
        }
        if case let .backdrop(name, _, inner, outer, _, _, _) = self.backdrops[self.backdropRow.selected] {
            self.gradient.type = .radial
            self.gradient.colors = [localModsColor(inner).cgColor, localModsColor(outer).cgColor]
            self.gradient.startPoint = CGPoint(x: 0.5, y: 0.4)
            self.gradient.endPoint = CGPoint(x: 1.0, y: 1.0)
            var model = ""
            var pattern = ""
            if case let .model(modelName, _, _, _) = self.models[self.modelRow.selected] {
                model = modelName
            }
            if !self.patterns.isEmpty, case let .pattern(patternName, _, _) = self.patterns[self.patternRow.selected] {
                pattern = patternName
            }
            self.previewSub.text = "\(model) · \(name) · \(pattern)"
        }
        self.previewTitle.text = "\(self.gift.title ?? "Gift") #\(self.number)"
        if case let .model(_, file, _, _) = self.models[self.modelRow.selected] {
            self.sticker.set(context: self.context, file: file, size: CGSize(width: 140.0, height: 140.0), animated: true)
        }
    }

    override func viewDidLayoutSubviews() {
        super.viewDidLayoutSubviews()
        self.scroll.frame = self.view.bounds
        let width = self.view.bounds.width
        var y: CGFloat = 12.0
        self.preview.frame = CGRect(x: 16.0, y: y, width: width - 32.0, height: 250.0)
        self.gradient.frame = self.preview.bounds
        self.sticker.frame = CGRect(x: (self.preview.bounds.width - 140.0) / 2.0, y: 20.0, width: 140.0, height: 140.0)
        self.previewTitle.frame = CGRect(x: 8.0, y: 172.0, width: self.preview.bounds.width - 16.0, height: 26.0)
        self.previewSub.frame = CGRect(x: 8.0, y: 202.0, width: self.preview.bounds.width - 16.0, height: 20.0)
        y += 250.0 + 16.0
        for row in [self.modelRow!, self.backdropRow!, self.patternRow!] {
            row.frame = CGRect(x: 0.0, y: y, width: width, height: 22.0 + 84.0)
            y += 22.0 + 84.0 + 12.0
        }
        self.numberField.frame = CGRect(x: 16.0, y: y, width: width - 32.0, height: 44.0)
        y += 44.0 + 16.0
        self.button.frame = CGRect(x: 16.0, y: y, width: width - 32.0, height: 52.0)
        y += 52.0 + 40.0
        self.scroll.contentSize = CGSize(width: width, height: y)
    }

    @objc private func givePressed() {
        self.view.endEditing(true)
        guard !self.models.isEmpty, !self.patterns.isEmpty, !self.backdrops.isEmpty else {
            return
        }
        LocalMods.enabled = true
        LocalMods.addNfts([LocalMods.Nft(giftId: self.gift.id, model: self.modelRow.selected, pattern: self.patternRow.selected, backdrop: self.backdropRow.selected, number: self.number)])
        self.onDone()
        self.navigationController?.popToRootViewController(animated: true)
    }
}

func localModsMakeGiftGrid(context: AccountContext, gifts: [StarGift.Gift], onPick: @escaping (StarGift.Gift) -> Void) -> UIViewController {
    return LocalGiftGridController(context: context, gifts: gifts, title: "Выберите подарок", badge: nil, modal: false, onPick: onPick)
}

func localModsMakeGiftCountGrid(context: AccountContext, gifts: [StarGift.Gift]) -> UIViewController {
    return LocalGiftGridController(context: context, gifts: gifts, title: "Подарки (тап = +1)", badge: { gift in
        let count = LocalMods.rawGifts[String(gift.id)] ?? 0
        return count > 0 ? "×\(count)" : nil
    }, modal: true, onPick: { gift in
        let count = LocalMods.rawGifts[String(gift.id)] ?? 0
        LocalMods.setGiftCount(id: gift.id, count: count + 1)
    })
}

func localModsMakeNftBuilder(context: AccountContext, gift: StarGift.Gift, onDone: @escaping () -> Void) -> UIViewController {
    return LocalNftBuilderController(context: context, gift: gift, onDone: onDone)
}
