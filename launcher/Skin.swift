// The Sims 2's look on macky-core's shared layout: colors, type, and the pictures read from the player's own copy.
import SwiftUI

/// Pictures the helper read from the player's copy (sims2_launcher_helper art). In memory only.
@MainActor @Observable final class Art {
    static let shared = Art()
    private var pictures: [String: NSImage] = [:]
    @ObservationIgnored private var faded: [String: NSImage] = [:]

    func set(_ new: [String: NSImage]) { pictures = new; faded = [:] }
    var isEmpty: Bool { pictures.isEmpty }
    subscript(_ name: String) -> NSImage? { pictures[name] }

    /// The same picture with less color (0 = gray). Done once on the picture, not on every frame.
    func callAsFunction(_ name: String, saturation: Double) -> NSImage? {
        guard saturation < 1 else { return self[name] }
        let key = "\(name) \(saturation)"
        if let ready = faded[key] { return ready }
        guard let picture = self[name], let data = picture.tiffRepresentation, let input = CIImage(data: data) else { return nil }
        let output = input.applyingFilter("CIColorControls", parameters: [kCIInputSaturationKey: saturation])
        guard let image = CIContext().createCGImage(output, from: input.extent) else { return nil }
        let result = NSImage(cgImage: image, size: picture.size)
        faded[key] = result
        return result
    }
}
@MainActor func art(_ name: String) -> NSImage? { Art.shared[name] }
@MainActor func art(_ name: String, saturation: Double) -> NSImage? { Art.shared(name, saturation: saturation) }

func rgb(_ hex: UInt32) -> Color {
    Color(red: Double(hex >> 16 & 255) / 255, green: Double(hex >> 8 & 255) / 255, blue: Double(hex & 255) / 255)
}

/// Skia Bold with figures as tall as the capitals (its own ones hang below the line, and "Sims 2" reads badly).
private func skia(_ size: CGFloat) -> Font {
    let figures: [NSFontDescriptor.FeatureKey: Int] = [.typeIdentifier: kNumberCaseType, .selectorIdentifier: kUpperCaseNumbersSelector]
    let face = NSFontDescriptor(name: "Skia-Regular_Bold", size: size).addingAttributes([.featureSettings: [figures]])
    return Font(NSFont(descriptor: face, size: size) ?? .boldSystemFont(ofSize: size))
}

/// Colors measured on the game's own windows (Base ui.package: CCC30135 and CCC30145 frames, CA202001 boxes,
/// AC76E180 buttons in their four states). Shapes are drawn, so they are sharp on Retina and work without a copy.
/// Type: the game uses ITC Benguiat Gothic Bold, which we may not ship; Skia Bold is the closest one macOS has.
@MainActor func sims2Skin(hasCopy: Bool) -> LauncherSkin {
    let icons: [LauncherSection: (String, String)] = [.home: ("home", "house.fill"), .content: ("packs", "square.stack.3d.up.fill"),
                                                      .copy: ("folder", "folder.fill"), .settings: ("gears", "gearshape.2.fill")]
    return LauncherSkin(
        title: L("sims2.launcher.name"), logo: hasCopy ? art("logo") : nil,
        backdrop: hasCopy ? art("map") : nil,
        backdropTint: hasCopy ? [rgb(0x1B2366).opacity(0.88), rgb(0x3A4494).opacity(0.72)] : [rgb(0x1B2366), rgb(0x4A549E)],
        frame: [rgb(0xA9B2FC), rgb(0x929CEE), rgb(0x8089C4)], glow: rgb(0xC4F0A0), outline: rgb(0x1A2070),
        bevelLight: rgb(0xD9DEFF).opacity(0.9), bevelDark: rgb(0x343C86).opacity(0.75), corner: 20, bulge: 5,
        strip: rgb(0xAEBDFF), card: rgb(0xB6C0F1), screen: rgb(0x81BEC6), cardCorner: 9,
        ink: rgb(0x05064E),
        heading: skia, text: { .custom("TrebuchetMS", fixedSize: $0) },
        button: [rgb(0xD0D9FF), rgb(0xAEBDFF)], buttonOn: [rgb(0xDCFFC0), rgb(0xB4FA80)], buttonOnEdge: rgb(0x00D800),
        focus: .white, on: [rgb(0x9BF36C), rgb(0x35C02C)], off: rgb(0x4B559F),
        play: [rgb(0xA6F77C), rgb(0x3CC234), rgb(0x1E8A26)], playGlyph: rgb(0x05064E), danger: rgb(0x8A0A2A),
        icon: { section, on in
            guard let (file, symbol) = icons[section] else { return nil }
            if hasCopy, let image = art("icon_\(file)\(on ? "_on" : "")") { return .image(image) }
            return .symbol(symbol)
        })
}

// MARK: Pictures and rows

struct PanelRow<Control: View>: View {
    let skin: LauncherSkin
    let title: String, detail: String
    @ViewBuilder var control: () -> Control
    var body: some View {
        HStack(spacing: 14) {
            VStack(alignment: .leading, spacing: 2) {
                Text(title).font(skin.heading(13))
                Text(detail).font(skin.text(12)).fixedSize(horizontal: false, vertical: true)
            }
            Spacer(minLength: 0)
            control()
        }
        .padding(.vertical, 8)
    }
}

/// The neighborhood seen from above, with light from the ground up.
private struct Neighborhood: View {
    var saturation = 1.0
    private var light: Color { saturation >= 1 ? rgb(0xD5F0A0) : saturation > 0 ? rgb(0xE0EBC8) : rgb(0xE6E6E6) }
    var body: some View {
        Color.clear.overlay {
            if let map = art("map", saturation: saturation) { Image(nsImage: map).resizable().interpolation(.high).scaledToFill() } else { rgb(0x8FA06A).saturation(saturation) }
        }
        .overlay {
            LinearGradient(stops: [.init(color: .clear, location: 0.3), .init(color: light.opacity(0.9), location: 1)],
                           startPoint: .top, endPoint: .bottom)
        }
    }
}

/// Three Sims waiting. Like in the "Preparing the game" screen, they are gray until the game is ready:
/// `colored` is how much of the picture has its color, from the left.
struct SimsPicture: View {
    let skin: LauncherSkin
    var colored = 1.0
    var body: some View {
        PanelPicture(skin: skin) {
            if colored < 1 {
                scene(0).overlay {
                    if colored > 0 {
                        scene(1).mask { LinearGradient(stops: [.init(color: .black, location: max(0, colored - 0.06)), .init(color: .clear, location: colored)], startPoint: .leading, endPoint: .trailing) }
                    }
                }
            } else { scene(1) }
        }
        .accessibilityHidden(true)
    }

    private func scene(_ saturation: Double) -> some View {
        Neighborhood(saturation: saturation).overlay(alignment: .bottom) {
            HStack(alignment: .bottom, spacing: 26) {
                ForEach(["sim2", "sim1", "sim3"], id: \.self) { name in
                    if let sim = art(name, saturation: saturation) { Image(nsImage: sim).resizable().interpolation(.high).scaledToFit() }
                }
            }
            .frame(maxHeight: 190).padding(.horizontal, 30).padding(.top, 14).padding(.bottom, 12)
        }
    }
}

/// A Sim with a thought balloon: what is missing, said the way the game says it. The text above says it in words.
struct ThinkingSim: View {
    let skin: LauncherSkin
    let sim: String, thought: String
    var body: some View {
        PanelPicture(skin: skin) {
            Neighborhood(saturation: 0.35).overlay {
                GeometryReader { g in
                    let h = min(g.size.height - 24, 210), balloon = h * 0.58
                    HStack(alignment: .top, spacing: 0) {
                        ZStack {
                            Circle().fill(.white).frame(width: balloon * 0.2).offset(x: balloon * 0.62, y: balloon * 0.36)
                            Circle().fill(.white).frame(width: balloon * 0.11).offset(x: balloon * 0.80, y: balloon * 0.46)
                            RoundedRectangle(cornerRadius: balloon * 0.42).fill(.white).frame(width: balloon * 1.25, height: balloon)
                            Image(systemName: thought).font(.system(size: balloon * 0.46, weight: .semibold)).foregroundStyle(skin.ink)
                        }
                        .frame(width: balloon * 1.8, height: balloon)
                        .compositingGroup().shadow(color: skin.outline.opacity(0.7), radius: 3, y: 1)
                        if let image = art(sim) { Image(nsImage: image).resizable().interpolation(.high).scaledToFit().frame(height: h * 0.9).padding(.top, h * 0.1) }
                    }
                    .frame(width: g.size.width, height: h)
                    .position(x: g.size.width / 2 - balloon * 0.4, y: g.size.height - 12 - h / 2)
                }
            }
        }
        .accessibilityHidden(true)
    }
}

// MARK: Packs

struct Pack: Identifiable {
    let id: String, name: String, stuff: Bool
}
/// In release order. The names are the products' own, the same in every language.
let allPacks: [Pack] = [
    .init(id: "EP1", name: "University", stuff: false),
    .init(id: "EP2", name: "Nightlife", stuff: false),
    .init(id: "EP3", name: "Open for Business", stuff: false),
    .init(id: "EP4", name: "Pets", stuff: false),
    .init(id: "EP5", name: "Seasons", stuff: false),
    .init(id: "EP6", name: "Bon Voyage", stuff: false),
    .init(id: "EP7", name: "FreeTime", stuff: false),
    .init(id: "EP8", name: "Apartment Life", stuff: false),
    .init(id: "SP1", name: "Family Fun", stuff: true),
    .init(id: "SP2", name: "Glamour Life", stuff: true),
    .init(id: "SP4", name: "Celebration!", stuff: true),
    .init(id: "SP5", name: "H&M Fashion", stuff: true),
    .init(id: "SP6", name: "Teen Style", stuff: true),
    .init(id: "SP7", name: "Kitchen & Bath", stuff: true),
    .init(id: "SP8", name: "IKEA Home", stuff: true),
    .init(id: "EP9", name: "Mansion & Garden", stuff: true),
]

/// Sharper icons put into the app when it was built (cmake/bundle_pack_art.cmake). Not every build has them.
@MainActor let bundledPackIcons: [String: NSImage] = Dictionary(uniqueKeysWithValues: allPacks.compactMap { pack in
    Bundle.main.url(forResource: pack.id, withExtension: "png", subdirectory: "packs")
        .flatMap { NSImage(contentsOf: $0) }.map { (pack.id, $0) }
})

struct PackGrid: View {
    let skin: LauncherSkin
    let packs: [Pack]
    var body: some View {
        VStack(spacing: 11) {
            group(L("sims2.launcher.expansions"), packs.filter { !$0.stuff })
            group(L("sims2.launcher.stuff"), packs.filter(\.stuff))
        }
    }

    @ViewBuilder private func group(_ title: String, _ packs: [Pack]) -> some View {
        if !packs.isEmpty {
            PanelCard(skin: skin, isList: true) {
                Text(title).font(skin.heading(14)).padding(.bottom, 3).accessibilityAddTraits(.isHeader)
                LazyVGrid(columns: Array(repeating: GridItem(.flexible(), spacing: 6, alignment: .leading), count: 4), spacing: 2) {
                    ForEach(packs) { p in
                        HStack(spacing: 8) { PackIcon(pack: p, side: 32); Text(p.name).font(skin.heading(13)).lineLimit(2) }
                            .frame(height: 44)
                            .accessibilityElement(children: .ignore).accessibilityLabel(L("sims2.launcher.pack_included", p.name))
                    }
                }
            }
        }
    }
}

struct PackIcon: View {
    let pack: Pack
    let side: CGFloat
    var body: some View {
        if let image = bundledPackIcons[pack.id] ?? art(pack.id) {
            Image(nsImage: image).resizable().interpolation(.high).scaledToFit().frame(width: side, height: side)
        } else {
            Image(systemName: "diamond.fill").resizable().scaledToFit().foregroundStyle(rgb(0x3F9A1F)).frame(width: side, height: side)
        }
    }
}
