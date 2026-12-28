// What the launcher knows and does. All the work is the helper's (tools/launcher_helper.mm); this keeps its answers.
import DiskArbitration
import SwiftUI

/// A copy of the game, as the helper describes it.
struct GameCopy: Equatable {
    var state: String, source: String, root: String, exe: String, origin: String
    var bytes: Int64
    var packs: [String]
    var installed: Bool, unfinished: Bool
    var inPlace: Bool                         // Steam's own folder: played from there, never copied nor deleted
    var playable: Bool { installed || (inPlace && state == "ok") }

    init(_ line: HelperLine) {
        state = line.text("state"); source = line.text("source"); root = line.text("root"); exe = line.text("exe"); origin = line.text("origin")
        bytes = line.number("bytes"); packs = line.list("packs")
        installed = line.flag("installed"); unfinished = line.flag("unfinished"); inPlace = line.flag("in_place")
    }
    @MainActor var name: String {
        switch source {
        case "steam": "The Sims 2 Legacy Collection"
        case "ea": "The Sims 2 Ultimate Collection"
        default: L("sims2.launcher.pc_install")
        }
    }
}

/// Real disks of this Mac with their real free space.
struct Disk: Identifiable {
    let id: String, name: String, free: Int64, isInternal: Bool, isCard: Bool
    @MainActor var kind: String { L(isCard ? "sims2.launcher.disk_card" : isInternal ? "sims2.launcher.disk_internal" : "sims2.launcher.disk_external") }
    /// Where the game goes on this disk: the same place for every MackyGames game.
    var place: GamePlace { GamePlace(disk: id, game: "The Sims 2") }

    /// The connection says it is an SD card; "removable" does not, because USB sticks are removable too.
    private static func isCard(_ u: URL) -> Bool {
        guard let session = DASessionCreate(nil), let disk = DADiskCreateFromVolumePath(nil, session, u as CFURL),
              let about = DADiskCopyDescription(disk) as? [String: Any] else { return false }
        return about[kDADiskDescriptionDeviceProtocolKey as String] as? String == "Secure Digital"
    }
    static var all: [Disk] {
        let keys: [URLResourceKey] = [.volumeLocalizedNameKey, .volumeAvailableCapacityForImportantUsageKey, .volumeAvailableCapacityKey, .volumeIsInternalKey, .volumeIsReadOnlyKey]
        return (FileManager.default.mountedVolumeURLs(includingResourceValuesForKeys: keys, options: .skipHiddenVolumes) ?? []).compactMap { u in
            guard let v = try? u.resourceValues(forKeys: Set(keys)), v.volumeIsReadOnly != true || u.path == "/" else { return nil }
            let free = max(v.volumeAvailableCapacityForImportantUsage ?? 0, Int64(v.volumeAvailableCapacity ?? 0))
            return Disk(id: u.path, name: v.volumeLocalizedName ?? u.lastPathComponent, free: free, isInternal: v.volumeIsInternal ?? false, isCard: isCard(u))
        }
    }
}

/// The part of the launcher on screen.
enum Page: Equatable { case loading, wizard, launcher }

/// Why the game can or cannot start.
enum Stage { case ready, offline, gone, steamClosed, preparing, failed, playing }

@MainActor @Observable final class Model {
    var page = Page.loading
    var step = Step.welcome
    var stage = Stage.ready
    var section = LauncherSection.home { didSet { showsLegal = false } }
    /// The legal notice, over Settings.
    var showsLegal = false

    // Texts
    private(set) var texts: [String: String] = [:]
    private(set) var languages: [(String, String)] = []
    private(set) var systemLanguage = ""

    // Settings, as they are on disk
    private(set) var language = "en"
    private(set) var languageChoice = ""
    private(set) var fullscreen = false
    private(set) var surround = true
    private(set) var share = false
    private(set) var shareAsked = true
    private(set) var keepsLog = true
    private(set) var root = ""

    // Copies
    private(set) var found: [GameCopy] = []    // on this Mac, not ours
    var original: GameCopy?                    // the one being installed
    private(set) var ours: GameCopy?           // the installed one
    private(set) var steamHasLibrary = false
    private(set) var steamHasGame = false
    private var unpacked: String?              // what came out of a .zip, deleted after the copy

    // Where
    var ownFolder: String?
    var chosenDisk = ""
    private(set) var disks = Disk.all
    var asksWhere = true

    // Work in progress
    private(set) var progress = HelperProgress()
    var asksToCancel = false
    private(set) var error = ""
    private(set) var failures = 0
    private(set) var report: URL?
    private(set) var reportFailed = false
    private(set) var firstStartPrepares = false
    private(set) var withoutTools = false
    private var run: HelperRun?
    private var game: Process?
    @ObservationIgnored private var waiting: Task<Void, Never>?

    private let helper = Bundle.main.bundleURL.appending(path: "Contents/Helpers/sims2_launcher_helper")
    private let home = NSHomeDirectory()
    var savesFolder: String { home + "/Documents/Games/The Sims 2" }
    var modsFolder: String { savesFolder + "/Downloads" }
    private var log: URL { URL(filePath: home).appending(path: "Library/Logs/MackyGames/The Sims 2.log") }

    // MARK: Helper

    private func ask(_ arguments: [String], _ each: (HelperLine) -> Void = { _ in }) async -> HelperEnd {
        await HelperRun(helper: helper, arguments: arguments).finish(each)
    }

    /// Something long that the player can stop.
    private func work(_ arguments: [String], _ each: (HelperLine) -> Void = { _ in }) async -> HelperEnd {
        let now = HelperRun(helper: helper, arguments: arguments)
        run = now
        progress = HelperProgress()
        defer { run = nil }
        return await now.finish { line in
            if line.text("state") == "running" { progress.update(line) } else { each(line) }
        }
    }
    func stopWork() { run?.cancel() }

    private func read(_ line: HelperLine) {
        guard line.text("result") == "settings" else { return }
        fullscreen = line.flag("fullscreen"); surround = line.flag("surround"); share = line.flag("share"); shareAsked = line.flag("share_asked")
        keepsLog = line.flag("log"); root = line.text("root"); setupDone = line.flag("setup")
        language = line.text("language"); languageChoice = line.text("language_choice")
    }
    private var setupDone = false

    private func set(_ key: String, _ value: String) async { _ = await ask(["set", key, value], read) }

    func setFullscreen(_ on: Bool) { fullscreen = on; Task { await set("fullscreen", on ? "1" : "0") } }
    func setSurround(_ on: Bool) { surround = on; Task { await set("surround", on ? "1" : "0") } }
    func setShare(_ on: Bool) { share = on; shareAsked = true; Task { await set("share", on ? "1" : "0") }; if step == .share { step = .done } }
    func setLog(_ on: Bool) { keepsLog = on; if !on { report = nil }; Task { await set("log", on ? "1" : "0") } }
    func setLanguage(_ code: String) {
        languageChoice = code
        Task { await set("language", code); await loadTexts(); await loadArt() }
    }

    private func loadTexts() async {
        var texts: [String: String] = [:], languages: [(String, String)] = []
        let folder = Bundle.main.resourceURL?.appending(path: "locale").path ?? ""
        _ = await ask(["texts", folder]) { line in
            switch line.text("result") {
            case "text": texts[line.text("key")] = line.text("value")
            case "language": languages.append((line.text("code"), line.text("name")))
            case "system_language": systemLanguage = line.text("name")
            default: break
            }
        }
        self.texts = texts; self.languages = languages
        NSApp.mainMenu = makeMenu()  // it speaks the same language
    }

    /// The pictures come from our copy or, before there is one, from the first one found.
    private func loadArt() async {
        let half = ours?.unfinished == true ? ours?.origin : nil  // half a copy may not have them yet
        guard let from = half ?? ours?.root ?? original?.root ?? found.first?.root else { return }
        var pictures: [String: NSImage] = [:]
        artRequest += 1
        let request = artRequest
        defer { if request == artRequest, !pictures.isEmpty { Art.shared.set(pictures) } }  // an older answer never wins
        _ = await ask(["art", from, language]) { line in
            if let data = Data(base64Encoded: line.text("png")), let image = NSImage(data: data) { pictures[line.text("name")] = image }
        }
    }
    @ObservationIgnored private var artRequest = 0

    /// Pictures of every screen need a copy to show, even when none is installed.
    func loadArtForShots() async {
        if let first = found.first(where: { $0.source == "steam" }) ?? found.first { original = first; prepareWhere(); if ours == nil { ours = first } }
        await loadArt()
    }

    // MARK: Opening

    func open() async {
        _ = await ask(["settings"], read)
        await loadTexts()
        await refresh()
        if let ours, ours.playable, setupDone {
            page = .launcher
        } else if let ours, ours.playable {
            step = .mods; page = .wizard          // copied, but closed before the end
        } else if let ours, ours.unfinished {
            step = .interrupted; page = .wizard
        } else if setupDone, !root.isEmpty {
            page = .launcher                      // it was installed, and its disk or its folder is not there
        } else {
            page = .wizard
            Task { await scan(); await loadArt() }  // the logo is the copy's own, as soon as there is one
            return
        }
        await loadArt()
    }

    /// Looks at our copy again.
    func refresh() async {
        ours = nil
        guard !root.isEmpty else { return }
        let parts = root.split(separator: "/")
        if parts.count > 2, parts[0] == "Volumes", !FileManager.default.fileExists(atPath: "/Volumes/\(parts[1])") { stage = .offline; return }
        _ = await ask(["check", root]) { line in
            if line.text("result") == "copy", line.text("state") != "not_the_game" { ours = GameCopy(line) }
        }
        if stage != .playing { stage = ours == nil ? .gone : .ready }
        if stage == .ready, needsSteam { stage = .steamClosed }
    }
    private var needsSteam: Bool { ours?.source == "steam" && NSRunningApplication.runningApplications(withBundleIdentifier: "com.valvesoftware.steam").isEmpty }
    var diskName: String { root.split(separator: "/").dropFirst().first.map(String.init) ?? "" }

    func scan() async {
        var copies: [GameCopy] = []
        _ = await ask(["scan"]) { line in
            switch line.text("result") {
            case "copy": let c = GameCopy(line); if !c.installed && !c.unfinished { copies.append(c) }
            case "steam": steamHasLibrary = line.flag("has_library"); steamHasGame = line.flag("downloaded")
            default: break
            }
        }
        found = copies.filter { $0.source == "steam" } + copies.filter { $0.source != "steam" }  // the first one is the one offered
    }

    // MARK: Which copy

    func search() {
        step = .searching
        Task { await scan(); step = found.isEmpty ? .noneFound : .source; if Art.shared.isEmpty { await loadArt() } }
    }

    func chooseSteam() {
        if let steam = found.first(where: { $0.source == "steam" }) { return choose(steam) }
        if NSWorkspace.shared.urlForApplication(withBundleIdentifier: "com.valvesoftware.steam") == nil { step = .steamMissing; return }
        step = steamHasLibrary ? .gameMissing : .steamSignIn
        if step == .steamSignIn { wait { [self] in await scan(); return steamHasLibrary } then: { [self] in chooseSteam() } }
    }
    func getSteam() {
        NSWorkspace.shared.open(URL(string: "https://store.steampowered.com/about/")!)
        step = .steamWaiting
        wait { NSWorkspace.shared.urlForApplication(withBundleIdentifier: "com.valvesoftware.steam") != nil } then: { [self] in chooseSteam() }
    }
    func openSteam() {
        guard let app = NSWorkspace.shared.urlForApplication(withBundleIdentifier: "com.valvesoftware.steam") else { return }
        NSWorkspace.shared.openApplication(at: app, configuration: .init())
    }
    func installWithSteam() {
        NSWorkspace.shared.open(URL(string: "steam://install/3314070")!)
        step = .steamDownloading
        wait { [self] in await scan(); return steamHasGame } then: { [self] in chooseSteam() }
    }

    /// Asks every three seconds until it is so, while the same step is on screen.
    private func wait(until ready: @escaping @MainActor () async -> Bool, then: @escaping @MainActor () -> Void) {
        waiting?.cancel()
        let here = step
        waiting = Task {
            while !Task.isCancelled {
                try? await Task.sleep(for: .seconds(3))
                guard step == here, !Task.isCancelled else { return }
                if await ready() { return step == here ? then() : () }
            }
        }
    }

    func choose(_ copy: GameCopy) { original = copy; step = .found; if copy.inPlace { asksWhere = false } else { prepareWhere() } }

    /// Steam's copy is played from Steam's folder: nothing to copy, so it goes straight to the mods.
    func useInPlace() {
        guard let original, original.inPlace else { return }
        Task {
            await set("root", original.root)
            ours = original                   // just checked: reading the disk again would only make the player wait
            step = .mods
            await loadArt()
        }
    }
    /// The copy chosen, or the installed one, stays where Steam put it. Before choosing, the one offered counts.
    var inPlace: Bool { (original ?? ours ?? (step == .source ? found.first : nil))?.inPlace == true }

    /// A folder or a .zip the player picked.
    func pick() {
        let panel = NSOpenPanel()
        panel.canChooseDirectories = true
        panel.allowedContentTypes = [.folder, .zip]
        guard panel.runModal() == .OK, let url = panel.url else { return }
        step = .checking
        Task {
            var folder = url.path
            guard FileManager.default.isReadableFile(atPath: folder) else { step = .noAccess; return }
            if url.pathExtension.lowercased() == "zip" {
                forgetUnpacked()
                guard let place = unpackFolder(for: url) else { error = "no_space"; step = .badZip; return }
                switch await work(["unpack", url.path, place]) {
                case .done: unpacked = place; folder = place
                case .cancelled: step = .source; return
                case .failed(let code, _): error = code; step = .badZip; return
                }
            }
            var copy: GameCopy?
            _ = await ask(["check", folder]) { line in if line.text("result") == "copy" { copy = GameCopy(line) } }
            switch copy?.state {
            case "ok": choose(copy!); if Art.shared.isEmpty { await loadArt() }
            case "incomplete": original = copy; step = .incomplete
            case "not_for_players": step = .modifiedFile
            default: step = .notTheGame
            }
            if step != .found { forgetUnpacked() }
        }
    }

    /// The disk with the most room: what comes out of the .zip is only there until the copy ends.
    private func unpackFolder(for zip: URL) -> String? {
        let size = (try? zip.resourceValues(forKeys: [.fileSizeKey]).fileSize).map(Int64.init) ?? 0
        guard let disk = Disk.all.max(by: { $0.free < $1.free }), disk.free > size * 2 else { return nil }
        let base = disk.id == "/" ? home + "/Library/Caches/MackyGames" : disk.id
        return base + "/.sims2-unpacked-" + UUID().uuidString
    }
    private func forgetUnpacked() {
        if let unpacked { try? FileManager.default.removeItem(atPath: unpacked) }
        unpacked = nil
    }

    // MARK: Where

    /// The copy plus what preparing it takes.
    var needed: Int64 { (original?.bytes ?? 0) + 3_000_000_000 }
    func fits(_ d: Disk) -> Bool { d.free > needed }

    func prepareWhere() {
        disks = Disk.all
        ownFolder = nil
        let room = disks.filter(fits)
        asksWhere = room.count != 1
        // This Mac's own disk if the game leaves it room to breathe; if not, the one with the most space.
        if let own = room.first(where: { $0.id == "/" }), own.free > needed + 20_000_000_000 { chosenDisk = own.id }
        else { chosenDisk = room.max { $0.free < $1.free }?.id ?? "" }
    }
    var destination: String? { ownFolder ?? place?.folder }
    var place: GamePlace? { ownFolder == nil ? disks.first { $0.id == chosenDisk }?.place : nil }
    func goToPlace() { asksWhere = true; step = chosenDisk.isEmpty ? .noRoom : .place }
    func searchDisks() { prepareWhere(); goToPlace() }

    func pickFolder() {
        let panel = NSOpenPanel()
        panel.canChooseDirectories = true; panel.canChooseFiles = false; panel.canCreateDirectories = true
        guard panel.runModal() == .OK, let url = panel.url else { return }
        guard FileManager.default.isWritableFile(atPath: url.path) else { step = .badFolder; return }
        ownFolder = url.appending(path: "The Sims 2").path
        step = .place
    }

    // MARK: Copy

    func copy() {
        guard let original, let destination else { return }
        step = .copying
        Task {
            root = destination
            place?.prepare()
            let end = await work(["copy", original.root, destination, original.source])
            asksToCancel = false
            switch end {
            case .done:
                forgetUnpacked()
                await refresh()
                step = .mods
                await loadArt()
            case .cancelled:
                if erasesAfterStop { await erase(); step = asksWhere ? .place : .found } else { step = .interrupted }
            case .failed(let code, _):
                error = code
                step = code == "no_space" ? .noRoom : code == "not_writable" ? .badFolder : .stopped
            }
            erasesAfterStop = false
        }
    }
    private var erasesAfterStop = false

    func resume() {
        guard let ours, original == nil else { return copy() }
        // The launcher was closed: the original is the one the copy was started from.
        Task {
            _ = await ask(["check", ours.origin]) { line in if line.text("result") == "copy", line.text("state") == "ok" { original = GameCopy(line) } }
            original?.source = ours.source
            guard original != nil else { error = "source_missing"; step = .stopped; return }
            ownFolder = ours.root
            copy()
        }
    }
    func cancelCopy() {
        if run != nil { erasesAfterStop = true; stopWork() } else { Task { asksToCancel = false; await erase(); original = nil; search() } }
    }
    /// false: some of it is still there, and we still know where.
    @discardableResult private func erase() async -> Bool {
        guard !root.isEmpty else { return true }
        guard ours?.inPlace != true else { return false }  // Steam's folder is not ours to delete
        if case .failed(let code, _) = await ask(["remove", root]), code != "dest_missing" { return false }
        await set("root", "")
        ours = nil
        return true
    }

    // MARK: Prepare and play

    func prepare() {
        guard let ours else { return }
        step = .preparing
        Task {
            let result = await prepareGame(ours.root)
            switch result {
            case .done: failures = 0; await finishSetup(slower: false)
            case .cancelled: step = .mods
            case .failed("tools_missing", _): step = .tools
            case .failed(let code, _): error = code; failures += 1; step = failures > 1 ? .failedAgain : .failed
            }
        }
    }
    private func prepareGame(_ root: String) async -> HelperEnd {
        await work(["prepare", root]) { line in if line.text("result") == "prepare" { firstStartPrepares = line.text("mode") == "after_first_start" } }
    }
    func installTools() {
        let install = Process()
        install.executableURL = URL(filePath: "/usr/bin/xcode-select")
        install.arguments = ["--install"]
        try? install.run()
        step = .toolsWaiting
        wait { FileManager.default.fileExists(atPath: "/Library/Developer/CommandLineTools/usr/bin/clang++") } then: { [self] in prepare() }
    }
    func finishSetup(slower: Bool) async {
        withoutTools = slower
        await set("setup", "1")
        step = shareAsked ? .done : .share
    }

    /// The round button. `slower`: without waiting for the preparation.
    func play(slower: Bool = false) {
        guard uninstalling != .running else { return }
        page = .launcher; section = .home
        Task {
            await refresh()
            guard stage == .ready, let ours else { return }
            _ = await ask(["before_play"])
            // Development only: what launch.cfg names (exe=, native_module=), over the copy the game finds by itself.
            if ProcessInfo.processInfo.environment["SIMS2_DEV_RUN"] == "1" { return start([], root: nil) }
            var arguments = ["--exe", ours.exe]
            if slower || withoutTools {
                arguments.append("--no-prepare")
            } else {
                stage = .preparing
                switch await prepareGame(ours.root) {
                case .done: break
                case .cancelled: stage = .ready; return
                case .failed(let code, _): error = code; stage = .failed; return
                }
            }
            start(arguments, root: ours.root)
        }
    }

    private func start(_ arguments: [String], root: String?) {
        let game = Process()
        game.executableURL = Bundle.main.bundleURL.appending(path: "Contents/MacOS/TheSims2")
        game.arguments = arguments
        game.environment = ProcessInfo.processInfo.environment.merging(root.map { ["SIMS2_GAME_DIR": $0] } ?? [:]) { $1 }.merging(gameWindow?.environment ?? [:]) { $1 }
        var output = FileHandle.nullDevice
        if keepsLog {
            try? FileManager.default.createDirectory(at: log.deletingLastPathComponent(), withIntermediateDirectories: true)
            FileManager.default.createFile(atPath: log.path, contents: nil)
            output = (try? FileHandle(forWritingTo: log)) ?? output
        }
        game.standardOutput = output
        game.standardError = output
        game.terminationHandler = { _ in Task { @MainActor [self] in await self.gameEnded() } }
        do { try game.run() } catch { self.error = "cannot_start"; stage = .failed; return }
        self.game = game
        stage = .playing
        gameWindow?.follow(game)
        NSApp.setActivationPolicy(.accessory)  // one icon in the Dock: the game's
    }
    var gameWindow: GameWindow?
    private func gameEnded() async {
        crashed = game.map { $0.terminationReason == .uncaughtSignal || $0.terminationStatus != 0 } ?? false
        game = nil
        stage = .ready
        gameWindow?.stop()
        NSApp.setActivationPolicy(.regular)
        NSApp.windows.first { $0.contentView is NSHostingView<Root> }?.makeKeyAndOrderFront(nil)
        NSApp.activate()
        _ = await ask(["settings"], read)
        await refresh()
    }
    private(set) var crashed = false

    // MARK: Our copy

    func openFolder(_ path: String) {
        try? FileManager.default.createDirectory(atPath: path, withIntermediateDirectories: true)
        NSWorkspace.shared.open(URL(filePath: path))
    }
    func locate() {
        let panel = NSOpenPanel()
        panel.canChooseDirectories = true; panel.canChooseFiles = false
        guard panel.runModal() == .OK, let url = panel.url else { return }
        Task {
            var ok = false
            _ = await ask(["check", url.path]) { line in ok = ok || GameCopy(line).playable }
            if ok { await set("root", url.path); await refresh(); await loadArt() }
        }
    }
    enum Uninstall { case idle, running, failed }
    private(set) var uninstalling = Uninstall.idle
    func uninstall() {
        // Steam removes what Steam installed, and it asks the player first.
        if ours?.inPlace == true { NSWorkspace.shared.open(URL(string: "steam://uninstall/3314070")!); return }
        uninstalling = .running
        Task {
            guard await erase() else { uninstalling = .failed; return }
            uninstalling = .idle
            await set("setup", "0")
            original = nil
            page = .wizard
            search()
        }
    }
    func reinstall() { Task { await set("setup", "0"); await set("root", ""); ours = nil; original = nil; page = .wizard; search() } }

    // MARK: Report

    func makeReport() {
        Task {
            let desktop = FileManager.default.urls(for: .desktopDirectory, in: .userDomainMask)[0]
            let day = Date.now.formatted(.iso8601.year().month().day())
            let zip = desktop.appending(path: "The Sims 2 - \(L("sims2.launcher.report_file")) \(day) \(Int(Date.now.timeIntervalSince1970) % 86400).zip")
            let end = await ask(["report", log.path, zip.path])
            report = end == .done ? zip : nil
            reportFailed = end != .done
        }
    }
}

/// How far a long job is, and how long it has left once there is enough to tell.
struct HelperProgress {
    private(set) var done: Int64 = 0, total: Int64 = 0, detail = ""
    private var started = Date.now, first: Int64?
    private(set) var minutesLeft: Int?

    init() {}
    var fraction: Double? { total > 0 ? min(0.99, Double(done) / Double(total)) : nil }
    mutating func update(_ line: HelperLine) {
        guard line.number("total") > 0 else { return }
        done = line.number("done"); total = line.number("total"); detail = line.text("detail")
        if first == nil { first = done; started = .now }
        let elapsed = Date.now.timeIntervalSince(started), step = done - (first ?? 0)
        if elapsed > 8, step > 0 { minutesLeft = max(1, Int((Double(total - done) * elapsed / Double(step) / 60).rounded(.up))) }
    }
}

@MainActor let model = Model()

/// A text of locale/<code>.strings, in the player's language. {0}, {1}... are the arguments.
@MainActor func L(_ key: String, _ arguments: Any...) -> String {
    var text = model.texts[key] ?? key
    for (i, a) in arguments.enumerated() { text = text.replacingOccurrences(of: "{\(i)}", with: "\(a)") }
    return text
}
@MainActor func gigabytes(_ n: Int64) -> String {  // rounds down: never promises space that is not there
    "\((n / 1_000_000_000).formatted(.number.locale(Locale(identifier: model.language)))) GB"
}
