// The Sims 2 on the launcher every game shares (macky-core, launcher/LauncherGame.swift): which copies it takes, what
// it can do and how it looks. The screens, the first run and the settings are macky-core's.
import SwiftUI

@main @MainActor struct Main {
    static func main() {
        let saves = NSHomeDirectory() + "/Documents/Games/The Sims 2"
        GameLauncher(
            title: "The Sims 2", prefix: "sims2", helper: "sims2_launcher_helper", folder: "The Sims 2", appearance: .aqua,
            sources: [(.steam, true), (.ea, true), (.pc, true), (.discs, false), (.appStore, false)],
            editions: [.steam: "The Sims 2 Legacy Collection", .ea: "The Sims 2 Ultimate Collection", .appStore: "Super Collection"],
            steamApp: 3314070, steamGigabytes: 14, packs: allPacks,
            settings: [.fullscreen, .surround, .share, .reports], languageIsTheGames: true, playsUnprepared: true,
            mods: saves + "/Downloads", saves: { _ in saves },
            legal: ["legal_trademarks", "legal_others"] + (bundledPackIcons.isEmpty ? [] : ["legal_credits"]),
            skin: { art, _ in sims2Skin(art) },
            picture: { art, skin, done in AnyView(SimsPicture(art: art, skin: skin, colored: done)) },
            thinking: { art, skin, mood, symbol in
                let sim = switch mood { case .looking: "sim2"; case .asking: "sim1"; case .waiting: "sim3"; case .missing: "sim4" }
                return AnyView(ThinkingSim(art: art, skin: skin, sim: sim, thought: symbol))
            },
            packIcon: { art, pack, side in AnyView(PackIcon(art: art, pack: pack, side: side)) }
        ).run()
    }
}
