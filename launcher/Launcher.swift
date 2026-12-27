// The launcher after the first run: play, packs, the copy and the settings.
import SwiftUI

struct Launcher: View {
    private var skin: LauncherSkin { sims2Skin(hasCopy: art("logo") != nil) }
    private var installed: Set<String> { Set(model.ours?.packs ?? []) }
    @State private var confirmsUninstall = false

    private var button: (String, MainAction, () -> Void) {
        switch model.stage {
        case .ready: (L("sims2.launcher.play"), .play, { model.play() })
        case .playing: (L("sims2.launcher.preparing_short"), .working(1), {})  // seen until the game's window is ready
        case .offline, .gone: (L("sims2.launcher.search_again"), .retry, { Task { await model.refresh() } })
        case .steamClosed: (L("sims2.launcher.open_steam"), .openStore, { model.openSteam() })
        case .preparing: (L("sims2.launcher.preparing_short"), .working(model.progress.fraction ?? 0), {})
        case .failed: (L("sims2.launcher.retry"), .retry, { model.play() })
        }
    }

    var body: some View {
        @Bindable var model = model
        LauncherLayout(skin: skin,
                       labels: [.home: L("sims2.launcher.home"), .content: L("sims2.launcher.packs"), .copy: L("sims2.launcher.your_copy"), .settings: L("sims2.launcher.settings")],
                       actionLabel: button.0,
                       version: L("sims2.launcher.version", Bundle.main.infoDictionary?["CFBundleShortVersionString"] as? String ?? ""),
                       action: button.1, section: $model.section, perform: button.2) {
            switch model.section {
            case .home: home
            case .content: content
            case .copy: yourCopy
            case .settings: if model.showsLegal { legal } else { settings }
            }
        }
        .buttonStyle(PanelButtonStyle(skin: skin))
        .toggleStyle(PanelToggleStyle(skin: skin))
        .progressViewStyle(PanelProgressStyle(skin: skin))
        .modifier(PanelDialog(skin: skin, isShown: confirmsUninstall, title: L("sims2.launcher.uninstall_title"), message: L("sims2.launcher.uninstall_message"),
                              keep: PanelAction(L("sims2.launcher.cancel")) { confirmsUninstall = false },
                              destroy: PanelAction(L("sims2.launcher.uninstall")) { confirmsUninstall = false; model.uninstall() }))
        .task(id: model.stage) {  // Steam opened, or the disk is back: nothing to press
            while [.offline, .steamClosed].contains(model.stage), (try? await Task.sleep(for: .seconds(3))) != nil { await model.refresh() }
        }
    }

    // MARK: Home

    @ViewBuilder private var home: some View {
        switch model.stage {
        case .offline: status(L("sims2.launcher.offline_title", model.diskName), L("sims2.launcher.offline_text"), "sim1", "externaldrive.badge.xmark")
        case .gone:
            status(L("sims2.launcher.gone_title"), L("sims2.launcher.gone_text"), "sim4", "folder.badge.questionmark",
                   [PanelAction(L("sims2.launcher.pick_folder")) { model.locate() }, PanelAction(L("sims2.launcher.install_again")) { model.reinstall() }])
        case .steamClosed: status(L("sims2.launcher.steam_sign_in_title"), L("sims2.launcher.steam_sign_in_text"), "sim3", "person.crop.circle.badge.questionmark")
        case .preparing:
            PanelPage(skin: skin, title: L("sims2.launcher.preparing_title"), subtitle: L("sims2.launcher.preparing_text")) {
                SimsPicture(skin: skin, colored: model.progress.fraction ?? 0)
                actions([PanelAction(L("sims2.launcher.cancel")) { model.stopWork() }])
            }
        case .failed:
            status(L("sims2.launcher.failed_title"), L("sims2.launcher.failed_text"), "sim1", "exclamationmark.triangle.fill",
                   [PanelAction(L("sims2.launcher.make_report")) { model.section = .settings; model.makeReport() }, PanelAction(L("sims2.launcher.play_slower")) { model.play(slower: true) }])
        case .ready, .playing:
            if model.crashed {
                status(L("sims2.launcher.crashed_title"), L("sims2.launcher.crashed_text"), "sim4", "exclamationmark.triangle.fill",
                       model.keepsLog ? [PanelAction(L("sims2.launcher.make_report")) { model.section = .settings; model.makeReport() }] : [])
            } else {
                PanelPage(skin: skin, title: L("sims2.launcher.name"), subtitle: installed.isEmpty ? L("sims2.launcher.only_base") : L("sims2.launcher.pack_count", installed.count)) {
                    SimsPicture(skin: skin)
                    if !installed.isEmpty { summary }
                }
            }
        }
    }

    /// Why the game cannot start now. What fixes it is the round button; other ways out go under the picture.
    private func status(_ title: String, _ detail: String, _ sim: String, _ thought: String, _ others: [PanelAction] = []) -> some View {
        PanelPage(skin: skin, title: title, subtitle: detail) {
            ThinkingSim(skin: skin, sim: sim, thought: thought)
            if !others.isEmpty { actions(others) }
        }
    }
    private func actions(_ all: [PanelAction]) -> some View {
        HStack(spacing: 9) {
            Spacer()
            ForEach(all.indices, id: \.self) { i in Button(all[i].label, action: all[i].perform) }
        }
    }

    private var summary: some View {
        Button { model.section = .content } label: {
            HStack(spacing: 6) {
                ForEach(allPacks.filter { installed.contains($0.id) }) { PackIcon(pack: $0, side: 28) }
                Spacer(minLength: 0)
            }
            .frame(height: 34).contentShape(Rectangle())
        }
        .buttonStyle(.plain)
        .accessibilityElement(children: .ignore).accessibilityAddTraits(.isButton)
        .accessibilityLabel(L("sims2.launcher.see_packs", installed.count))
    }

    // MARK: Packs

    private var content: some View {
        PanelPage(skin: skin, title: L("sims2.launcher.packs"),
                  subtitle: installed.isEmpty ? L("sims2.launcher.only_base") : L("sims2.launcher.packs_of", installed.count, allPacks.count)) {
            HStack(alignment: .top, spacing: 12) {
                column(L("sims2.launcher.expansions"), allPacks.filter { !$0.stuff })
                column(L("sims2.launcher.stuff"), allPacks.filter(\.stuff))
            }
        }
    }
    private func column(_ title: String, _ packs: [Pack]) -> some View {
        PanelCard(skin: skin, isList: true) {
            Text(title).font(skin.heading(14)).padding(.bottom, 6).accessibilityAddTraits(.isHeader)
            ForEach(packs) { p in
                let on = installed.contains(p.id)
                HStack(spacing: 10) {
                    PackIcon(pack: p, side: 32).frame(width: 40).saturation(on ? 1 : 0).opacity(on ? 1 : 0.45)
                    VStack(alignment: .leading, spacing: 1) {
                        Text(p.name).font(skin.heading(13))
                        if !on { Text(L("sims2.launcher.not_in_copy")).font(skin.text(12)) }
                    }
                    Spacer(minLength: 0)
                    if on { PanelCheck(skin: skin) }
                }
                .frame(height: 48)
                .accessibilityElement(children: .ignore)
                .accessibilityLabel(on ? L("sims2.launcher.pack_included", p.name) : "\(p.name), \(L("sims2.launcher.not_in_copy"))")
            }
        }
    }

    // MARK: Your copy

    private var yourCopy: some View {
        let away = [.offline, .gone].contains(model.stage)
        let uninstall = switch model.uninstalling {
        case _ where away: "uninstall_away"
        case .idle: model.ours?.inPlace == true ? "uninstall_steam" : "uninstall_detail"
        case .running: "uninstall_running"
        case .failed: "uninstall_failed"
        }
        return PanelPage(skin: skin, title: L("sims2.launcher.your_copy"), subtitle: model.ours?.name ?? "") {
            PanelCard(skin: skin) {
                PanelRow(skin: skin, title: L("sims2.launcher.files_row"), detail: model.root.replacingOccurrences(of: NSHomeDirectory(), with: "~")) {
                    Button(L("sims2.launcher.open_game")) { model.openFolder(model.root) }.disabled(away)
                }
                PanelDivider(skin: skin)
                PanelRow(skin: skin, title: L("sims2.launcher.mods_row"), detail: L("sims2.launcher.mods_row_later")) { Button(L("sims2.launcher.open_mods")) { model.openFolder(model.modsFolder) } }
                PanelDivider(skin: skin)
                PanelRow(skin: skin, title: L("sims2.launcher.saves_row"), detail: model.savesFolder.replacingOccurrences(of: NSHomeDirectory(), with: "~")) { Button(L("sims2.launcher.open_saves")) { model.openFolder(model.savesFolder) } }
                PanelDivider(skin: skin)
                PanelRow(skin: skin, title: L("sims2.launcher.uninstall"), detail: L("sims2.launcher.\(uninstall)")) {
                    Button(L("sims2.launcher.uninstall") + "…") { if model.ours?.inPlace == true { model.uninstall() } else { confirmsUninstall = true } }.disabled(away || model.stage == .preparing || model.uninstalling == .running)
                }
            }
        }
    }

    // MARK: Settings

    private var settings: some View {
        PanelPage(skin: skin, title: L("sims2.launcher.settings"), subtitle: L("sims2.launcher.settings_text")) {
            PanelCard(skin: skin) {
                PanelRow(skin: skin, title: L("sims2.launcher.open_in"), detail: L("sims2.launcher.open_in_detail")) {
                    PanelChoice(skin: skin, label: L("sims2.launcher.open_in"), options: [(true, L("sims2.launcher.full_screen")), (false, L("sims2.launcher.window"))],
                                selection: Binding(get: { model.fullscreen }, set: { model.setFullscreen($0) }))
                }
                PanelDivider(skin: skin)
                PanelRow(skin: skin, title: L("sims2.launcher.language"), detail: L("sims2.launcher.language_detail")) { LanguagePicker(skin: skin) }
                PanelDivider(skin: skin)
                toggle("surround", model.surround) { model.setSurround($0) }
                PanelDivider(skin: skin)
                toggle("share", model.share) { model.setShare($0) }
                PanelDivider(skin: skin)
                PanelRow(skin: skin, title: L("sims2.launcher.log_row"), detail: L("sims2.launcher.log_detail")) {
                    HStack(spacing: 10) {
                        Button(L("sims2.launcher.make_report")) { model.makeReport() }.disabled(!model.keepsLog)
                        Toggle(L("sims2.launcher.log_row"), isOn: Binding(get: { model.keepsLog }, set: { model.setLog($0) })).labelsHidden()
                    }
                }
                ReportRow(skin: skin)
            }
            HStack(spacing: 9) {
                Text(L("sims2.launcher.in_game")).font(skin.text(12))
                Spacer(minLength: 0)
                Button(L("sims2.launcher.legal")) { model.showsLegal = true }
            }
        }
    }

    private var legal: some View {
        PanelPage(skin: skin, title: L("sims2.launcher.legal"), subtitle: L("sims2.launcher.legal_affiliation")) {
            PanelCard(skin: skin) {
                VStack(alignment: .leading, spacing: 10) {
                    Text(L("sims2.launcher.legal_trademarks"))
                    Text(L("sims2.launcher.legal_others"))
                    if !bundledPackIcons.isEmpty { Text(L("sims2.launcher.legal_credits")) }
                }
                .font(skin.text(13)).fixedSize(horizontal: false, vertical: true).frame(maxWidth: .infinity, alignment: .leading)
            }
            HStack {
                Spacer()
                Button(L("sims2.launcher.back")) { model.showsLegal = false }.keyboardShortcut(.cancelAction)
            }
        }
    }
    private func toggle(_ key: String, _ on: Bool, _ change: @escaping @MainActor @Sendable (Bool) -> Void) -> some View {
        PanelRow(skin: skin, title: L("sims2.launcher.\(key)_row"), detail: L("sims2.launcher.\(key)_detail")) {
            Toggle(L("sims2.launcher.\(key)_row"), isOn: Binding(get: { on }, set: change)).labelsHidden()
        }
    }
}

/// The report that was just made, and how to send it. Nothing until there is one.
struct ReportRow: View {
    let skin: LauncherSkin
    var body: some View {
        if let report = model.report {
            PanelRow(skin: skin, title: L("sims2.launcher.report_ready"), detail: L("sims2.launcher.report_detail", report.lastPathComponent)) {
                HStack(spacing: 8) {
                    Button(L("sims2.launcher.show_in_finder")) { NSWorkspace.shared.activateFileViewerSelecting([report]) }
                    ShareLink(item: report) { Text(L("sims2.launcher.send")) }  // the macOS share menu: Mail, AirDrop, Messages
                }
            }
        } else if model.reportFailed { PanelNote(skin: skin, text: L("sims2.launcher.report_failed")) }
    }
}
