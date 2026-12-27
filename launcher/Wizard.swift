// The first run: which copy, where, copy, mods, prepare. It ends in the launcher (Launcher.swift).
import SwiftUI

/// Every screen and state of the first run, in the order a player meets them.
enum Step: String, CaseIterable {
    case welcome
    case searching, source, noneFound
    case steamMissing, steamWaiting, steamSignIn, gameMissing, steamDownloading, eaGuide, pcGuide
    case checking, found
    case notTheGame, incomplete, badZip, modifiedFile, noAccess
    case place, noRoom, badFolder
    case copying, stopped, interrupted
    case mods
    case preparing, tools, toolsWaiting, failed, failedAgain
    case share
    case done
    /// Where it falls in the five steps; 5 = all of them done. With one disk the player sees four (no "where").
    var shown: Int {
        switch self {
        case .place, .noRoom, .badFolder: 1
        case .copying, .stopped, .interrupted: 2
        case .mods: 3
        case .preparing, .tools, .toolsWaiting, .failed, .failedAgain: 4
        case .share, .done: 5
        default: 0
        }
    }
}

/// What a state says and offers. `sim` and `thought`: who thinks of what in the picture.
private struct Screen {
    var title: String, subtitle: String
    var back: PanelAction?
    var others: [PanelAction] = []
    var next: PanelAction?
    var sim = "sim1", thought = ""
}

struct LanguagePicker: View {
    let skin: LauncherSkin
    var body: some View {
        PanelPicker(skin: skin, label: L("sims2.launcher.language"), options: [("", L("sims2.launcher.follow_system", model.systemLanguage))] + model.languages,
                    setsFirstApart: true, selection: Binding(get: { model.languageChoice }, set: { model.setLanguage($0) }))
    }
}

struct Wizard: View {
    private var skin: LauncherSkin { sims2Skin(hasCopy: art("logo") != nil) }  // the logo is the copy's own: without one, its name
    private var step: Step { model.step }
    private var names: [String] {
        let all = ["copy", "place", "copying", "mods", "prepare"].map { L("sims2.launcher.step_\($0)") }
        return model.inPlace ? [all[0]] + all[3...] : model.asksWhere ? all : [all[0]] + all[2...]
    }
    private var position: Int { step.shown < 1 ? 0 : model.inPlace ? max(0, step.shown - 2) : model.asksWhere ? step.shown : step.shown - 1 }

    var body: some View {
        let now = screen
        Group {
            if step == .welcome {
                WelcomeLayout(skin: skin, title: now.title, message: now.subtitle, start: now.next!) {
                    HStack(spacing: 9) {
                        symbol("globe").accessibilityHidden(true)  // found even by who cannot read the language on screen
                        Text(L("sims2.launcher.language")).font(skin.heading(14)).accessibilityHidden(true)
                        LanguagePicker(skin: skin)
                    }
                }
            } else {
                WizardLayout(skin: skin, steps: names, current: position,
                             progressLabel: position == names.count ? L("sims2.launcher.steps_done", names.count) : L("sims2.launcher.step_of", position + 1, names.count, names[position]),
                             back: now.back, others: now.others, next: now.next) {
                    PanelPage(skin: skin, title: now.title, subtitle: now.subtitle) { content }
                }
            }
        }
        .modifier(PanelDialog(skin: skin, isShown: model.asksToCancel, title: L("sims2.launcher.cancel_title"),
                              message: L("sims2.launcher.cancel_message", gigabytes(max(model.progress.done, model.ours?.bytes ?? 0))),
                              keep: PanelAction(L("sims2.launcher.keep_copying")) { model.asksToCancel = false },
                              destroy: PanelAction(L("sims2.launcher.erase_and_cancel")) { model.cancelCopy() }))
        .buttonStyle(PanelButtonStyle(skin: skin))
        .progressViewStyle(PanelProgressStyle(skin: skin))
        .onChange(of: step) { AccessibilityNotification.Announcement(screen.title).post() }
    }

    private func to(_ key: String, _ other: Step) -> PanelAction { PanelAction(L(key)) { model.step = other } }
    private func act(_ key: String, enabled: Bool = true, _ perform: @escaping () -> Void = {}) -> PanelAction { PanelAction(L(key), enabled: enabled, perform: perform) }
    /// A state whose texts are "<name>_title" and "<name>_text".
    private func say(_ name: String, _ arguments: String..., back: PanelAction? = nil, others: [PanelAction] = [], next: PanelAction? = nil,
                     sim: String = "sim1", thought: String = "") -> Screen {
        var text = L("sims2.launcher.\(name)_text")
        for (i, a) in arguments.enumerated() { text = text.replacingOccurrences(of: "{\(i)}", with: a) }
        return Screen(title: L("sims2.launcher.\(name)_title"), subtitle: text, back: back, others: others, next: next, sim: sim, thought: thought)
    }

    private var screen: Screen {
        let sources = act("sims2.launcher.back") { model.stopWork(); model.step = model.found.isEmpty ? .noneFound : .source }
        let welcome = to("sims2.launcher.back", .welcome)
        let pickOther = act("sims2.launcher.pick_other") { model.pick() }
        let pickFolder = act("sims2.launcher.pick_folder") { model.pickFolder() }
        let mods = to("sims2.launcher.back", .mods)
        let retry = act("sims2.launcher.retry") { model.prepare() }
        let slower = act("sims2.launcher.play_slower") { Task { await model.finishSetup(slower: true) } }
        let cancel = act("sims2.launcher.cancel") { model.asksToCancel = true }
        return switch step {
        case .welcome: say("welcome", next: act("sims2.launcher.start") { model.search() })
        // 1. Your copy
        case .searching: say("source", back: welcome, next: act("sims2.launcher.review", enabled: false))
        case .source: say("source", back: welcome, next: act("sims2.launcher.review", enabled: model.original != nil || !model.found.isEmpty) { if let c = model.original ?? model.found.first { model.choose(c) } })
        case .noneFound: Screen(title: L("sims2.launcher.source_title"), subtitle: L("sims2.launcher.none_found_text"), back: welcome, next: act("sims2.launcher.review", enabled: false))
        case .steamMissing: say("steam_missing", back: sources, next: act("sims2.launcher.get_steam") { model.getSteam() }, sim: "sim3", thought: "arrow.down.app.fill")
        case .steamWaiting: say("steam_waiting", back: sources, others: [act("sims2.launcher.open_page") { model.getSteam() }], sim: "sim3", thought: "arrow.down.app.fill")
        case .steamSignIn: say("steam_sign_in", back: sources, next: act("sims2.launcher.open_steam") { model.openSteam() }, sim: "sim3", thought: "person.crop.circle.badge.questionmark")
        case .gameMissing: say("game_missing", back: sources, others: [act("sims2.launcher.pick_folder") { model.pick() }], next: act("sims2.launcher.install_with_steam") { model.installWithSteam() }, sim: "sim3", thought: "arrow.down.circle.fill")
        case .steamDownloading: say("steam_downloading", back: sources, others: [act("sims2.launcher.open_steam") { model.openSteam() }], sim: "sim2", thought: "arrow.down.circle.fill")
        case .eaGuide: say("ea", back: sources, next: act("sims2.launcher.pick_zip") { model.pick() }, sim: "sim1", thought: "doc.zipper")
        case .pcGuide: say("pc", back: sources, next: act("sims2.launcher.pick_zip") { model.pick() }, sim: "sim1", thought: "folder.fill")
        case .checking: say("checking", back: sources, sim: "sim2", thought: "magnifyingglass")
        case .found: foundScreen(sources)
        case .notTheGame: say("not_the_game", back: sources, next: pickOther, sim: "sim1", thought: "folder.badge.questionmark")
        case .incomplete: say("incomplete", back: sources, next: pickOther, sim: "sim4", thought: "puzzlepiece.extension.fill")
        case .badZip: say(model.error == "no_space" ? "zip_no_room" : "bad_zip", back: sources, next: pickOther, sim: "sim1", thought: "doc.zipper")
        case .modifiedFile: say("modified", back: sources, next: pickOther, sim: "sim4", thought: "wrench.and.screwdriver.fill")
        case .noAccess: say("no_access", back: sources, others: [act("sims2.launcher.open_privacy") { NSWorkspace.shared.open(URL(string: "x-apple.systempreferences:com.apple.preference.security?Privacy_FilesAndFolders")!) }],
                            next: pickOther, sim: "sim1", thought: "lock.fill")
        // 2. Where
        case .place, .badFolder:
            say("place", gigabytes(model.original?.bytes ?? 0), gigabytes(model.needed), back: to("sims2.launcher.back", .found), others: [pickFolder],
                next: act("sims2.launcher.copy_here", enabled: step == .place && model.destination != nil) { model.copy() })
        case .noRoom:
            say("no_room", gigabytes(model.needed), back: to("sims2.launcher.back", .found), others: [pickFolder, act("sims2.launcher.search_again") { model.searchDisks() }],
                next: act("sims2.launcher.copy_here", enabled: false))
        // 3. Copy
        case .copying: say("copying", back: cancel, others: [act("sims2.launcher.pause") { model.stopWork() }])
        case .stopped:
            say(["source_missing", "dest_missing"].contains(model.error) ? "stopped_disk" : "stopped", back: cancel, next: act("sims2.launcher.continue_copy") { model.resume() },
                sim: "sim1", thought: "externaldrive.badge.xmark")
        case .interrupted: say("interrupted", back: cancel, next: act("sims2.launcher.continue_copy") { model.resume() }, sim: "sim4", thought: "clock.arrow.circlepath")
        // 4. Mods
        case .mods: say("mods", next: act("sims2.launcher.prepare") { model.prepare() }, sim: "sim2", thought: "paintbrush.pointed.fill")
        // 5. Prepare
        case .preparing: say("preparing", back: act("sims2.launcher.cancel") { model.stopWork() })
        case .tools: say("tools", back: mods, others: [slower], next: act("sims2.launcher.install_tools") { model.installTools() }, sim: "sim3", thought: "wrench.adjustable.fill")
        case .toolsWaiting: say("tools_waiting", back: mods, others: [slower], sim: "sim3", thought: "wrench.adjustable.fill")
        case .failed: say("failed", back: mods, others: [reportAction], next: retry, sim: "sim1", thought: "exclamationmark.triangle.fill")
        case .failedAgain: say("failed", back: mods, others: [reportAction, slower], next: retry, sim: "sim1", thought: "exclamationmark.triangle.fill")
        // Its own moment, once everything is ready. Nothing is chosen beforehand and both answers look the same.
        case .share: say("share", others: [act("sims2.launcher.share_no") { model.setShare(false) }, act("sims2.launcher.share_yes") { model.setShare(true) }])
        case .done:
            Screen(title: L("sims2.launcher.done_title"), subtitle: L(model.withoutTools ? "sims2.launcher.done_slow_text" : model.firstStartPrepares ? "sims2.launcher.done_first_text" : "sims2.launcher.done_text"),
                   next: act("sims2.launcher.play") { model.play() })
        }
    }

    private var reportAction: PanelAction { act("sims2.launcher.make_report") { model.makeReport() } }

    /// With only one disk with room there is nothing to choose: it is said, and it can be changed.
    private func foundScreen(_ back: PanelAction) -> Screen {
        guard let copy = model.original else { return say("checking", back: back) }
        var text = copy.name + " · " + gigabytes(copy.bytes)
        if copy.packs.isEmpty { text += " · " + L("sims2.launcher.only_base") }
        if copy.inPlace {
            return Screen(title: L("sims2.launcher.found_title"), subtitle: text + ". " + L("sims2.launcher.steam_in_place"), back: back, next: act("sims2.launcher.next") { model.useInPlace() })
        }
        if model.asksWhere { return Screen(title: L("sims2.launcher.found_title"), subtitle: text, back: back, next: act("sims2.launcher.choose_place") { model.goToPlace() }) }
        text += ". " + L("sims2.launcher.goes_to", model.disks.first { $0.id == model.chosenDisk }?.name ?? "")
        return Screen(title: L("sims2.launcher.found_title"), subtitle: text, back: back, others: [act("sims2.launcher.change_place") { model.goToPlace() }],
                      next: act("sims2.launcher.copy_game") { model.copy() })
    }

    // MARK: What each state shows

    @ViewBuilder private var content: some View {
        switch step {
        case .searching, .source, .noneFound: sources
        case .checking: busy(L("sims2.launcher.reading_copy")); thinking
        case .found:
            if let packs = model.original?.packs, !packs.isEmpty { PackGrid(skin: skin, packs: allPacks.filter { packs.contains($0.id) }) } else { SimsPicture(skin: skin) }
        case .steamWaiting: busy(L("sims2.launcher.looking_for_steam")); thinking
        case .steamDownloading: busy(L("sims2.launcher.waiting_for_steam")); thinking
        case .eaGuide: guide("ea"); thinking
        case .pcGuide: guide("pc"); thinking
        case .place, .noRoom, .badFolder: places
        case .copying:
            bar(copying, amount)
            SimsPicture(skin: skin, colored: model.progress.fraction ?? 0)
        case .stopped: bar(L("sims2.launcher.copy_paused"), amount); thinking
        case .interrupted: thinking
        case .mods: modRows
        case .preparing:
            bar(L("sims2.launcher.translating"), left)
            SimsPicture(skin: skin, colored: model.progress.fraction ?? 0)
        case .toolsWaiting: busy(L("sims2.launcher.installing_tools")); thinking
        case .failed, .failedAgain: ReportRow(skin: skin); thinking
        case .share: sharing; SimsPicture(skin: skin)
        case .done: SimsPicture(skin: skin)
        default: thinking
        }
    }

    private var thinking: some View { ThinkingSim(skin: skin, sim: screen.sim, thought: screen.thought) }

    /// "Copying Seasons": the first folder of the file says which pack it is.
    private var copying: String {
        let folder = model.progress.detail
        let pack = allPacks.first { folder.contains("/\($0.id)/") || folder.hasPrefix("\($0.id)/") }
        return L("sims2.launcher.copying_what", pack?.name ?? L("sims2.launcher.base_game"))
    }
    private var amount: String {
        let p = model.progress
        guard p.total > 0 else { return "" }
        return L("sims2.launcher.amount", (Double(p.done) / 1e9).formatted(.number.precision(.fractionLength(1)).locale(Locale(identifier: model.language))), gigabytes(p.total)) + leftSuffix
    }
    private var left: String { (model.progress.fraction?.formatted(.percent.precision(.fractionLength(0)).locale(Locale(identifier: model.language))) ?? "") + leftSuffix }
    private var leftSuffix: String { model.progress.minutesLeft.map { " · " + L("sims2.launcher.minutes_left", $0) } ?? "" }

    private var sources: some View {
        let steam = model.found.first { $0.source == "steam" }, ea = model.found.first { $0.source == "ea" }
        let chosen = step == .source ? (model.original ?? model.found.first)?.root : nil
        let searching = L("sims2.launcher.searching")
        return VStack(alignment: .leading, spacing: 4) {
            PanelOption(skin: skin, title: "Steam", detail: step == .searching ? searching : steam.map { $0.name + " · " + gigabytes($0.bytes) } ?? L("sims2.launcher.steam_none"),
                        selected: steam != nil && chosen == steam?.root, perform: { if let steam { model.original = steam } else { model.chooseSteam() } }) { symbol("gamecontroller.fill") }
            PanelOption(skin: skin, title: ea == nil ? "EA App…" : "EA App", detail: ea.map { $0.name + " · " + gigabytes($0.bytes) } ?? L("sims2.launcher.ea_none"),
                        selected: ea != nil && chosen == ea?.root, perform: { if let ea { model.original = ea } else { model.step = .eaGuide } }) { symbol("doc.zipper") }
            PanelOption(skin: skin, title: L("sims2.launcher.pc_option"), detail: L("sims2.launcher.pc_detail"), selected: false, perform: { model.step = .pcGuide }) { symbol("folder.fill") }
            PanelOption(skin: skin, title: L("sims2.launcher.discs_option"), detail: L("sims2.launcher.discs_detail"), selected: false, enabled: false, perform: {}) { symbol("opticaldisc.fill") }
            PanelOption(skin: skin, title: "Mac App Store", detail: L("sims2.launcher.super_collection"), selected: false, enabled: false, perform: {}) { symbol("apple.logo") }
        }
        .disabled(step == .searching)
    }

    /// How to take the game out of a PC: done over there, so it has to be readable at a glance.
    private func guide(_ kind: String) -> some View {
        PanelCard(skin: skin) {
            ForEach(1...3, id: \.self) { i in
                let title = L("sims2.launcher.\(kind)_guide\(i)_title"), text = L("sims2.launcher.\(kind)_guide\(i)_text")
                if i > 1 { PanelDivider(skin: skin) }
                HStack(spacing: 13) {
                    Text("\(i)").font(skin.heading(22)).frame(width: 26).accessibilityHidden(true)
                    PanelRow(skin: skin, title: title, detail: text) { EmptyView() }
                }
                .accessibilityElement(children: .ignore).accessibilityLabel("\(i). \(title). \(text)")
            }
        }
    }

    private var places: some View {
        VStack(alignment: .leading, spacing: 9) {
            ViewThatFits(in: .vertical) {  // a Mac can have many disks
                diskList
                ScrollView { diskList.padding(7) }.padding(-7)  // room for the ring of the keyboard
            }
            if step == .badFolder { PanelNote(skin: skin, text: L("sims2.launcher.bad_folder")) }
            else if step == .place, let place = model.place { Text(L("sims2.launcher.new_folder", place.home.replacingOccurrences(of: NSHomeDirectory(), with: "~").replacingOccurrences(of: "/Volumes/", with: ""))).font(skin.text(13)) }
        }
    }

    private var diskList: some View {
        VStack(spacing: 9) {
            if let own = model.ownFolder {
                PanelOption(skin: skin, title: L("sims2.launcher.own_folder"), detail: own.replacingOccurrences(of: NSHomeDirectory(), with: "~"), selected: step == .place, perform: { model.step = .place }) { symbol("folder.fill") }
            }
            ForEach(model.disks) { d in
                let fits = model.fits(d)
                PanelOption(skin: skin, title: d.name, detail: L("sims2.launcher.disk_free", d.kind, gigabytes(d.free)) + (fits ? "" : ". " + L("sims2.launcher.disk_needs", gigabytes(model.needed))),
                            selected: step == .place && model.ownFolder == nil && model.chosenDisk == d.id, enabled: fits,
                            perform: { model.chosenDisk = d.id; model.ownFolder = nil; model.step = .place }) { symbol(d.isCard ? "sdcard.fill" : d.isInternal ? "internaldrive.fill" : "externaldrive.fill") }
            }
        }
    }

    @ViewBuilder private var modRows: some View {
        PanelCard(skin: skin) {
            PanelRow(skin: skin, title: L("sims2.launcher.mods_row"), detail: L("sims2.launcher.mods_row_detail")) { Button(L("sims2.launcher.open_mods")) { model.openFolder(model.modsFolder) } }
            PanelDivider(skin: skin)
            PanelRow(skin: skin, title: L("sims2.launcher.replace_row"), detail: L(model.inPlace ? "sims2.launcher.replace_row_steam" : "sims2.launcher.replace_row_detail")) { Button(L("sims2.launcher.open_game")) { model.openFolder(model.root) } }
        }
        Text(L("sims2.launcher.mods_later")).font(skin.text(13))
        thinking
    }

    /// How sharing works, in the order it happens, so the player knows what a yes does.
    private var sharing: some View {
        PanelCard(skin: skin) {
            ForEach(Array(["cpu", "arrow.up.circle.fill", "person.3.fill"].enumerated()), id: \.offset) { i, icon in
                if i > 0 { PanelDivider(skin: skin) }
                HStack(spacing: 13) {
                    symbol(icon).frame(width: 42).accessibilityHidden(true)
                    PanelRow(skin: skin, title: L("sims2.launcher.share_how\(i + 1)_title"), detail: L("sims2.launcher.share_how\(i + 1)_text")) { EmptyView() }
                }
                .accessibilityElement(children: .combine)
            }
        }
    }

    private func symbol(_ name: String) -> some View { Image(systemName: name).font(.system(size: 22, weight: .semibold)) }

    private func bar(_ what: String, _ amount: String) -> some View {
        PanelCard(skin: skin) {
            VStack(alignment: .leading, spacing: 8) {
                HStack { Text(what).font(skin.heading(13)); Spacer(); Text(amount).font(skin.text(13)) }.accessibilityHidden(true)
                if let done = model.progress.fraction { ProgressView(value: done).accessibilityLabel(what).accessibilityValue(amount) } else { ProgressView().accessibilityLabel(what) }
            }
            .padding(.vertical, 6)
        }
    }

    private func busy(_ what: String) -> some View {
        PanelCard(skin: skin) {
            VStack(alignment: .leading, spacing: 8) {
                Text(what).font(skin.heading(13)).accessibilityHidden(true)
                ProgressView().accessibilityLabel(what)
            }
            .padding(.vertical, 6)
        }
    }
}
