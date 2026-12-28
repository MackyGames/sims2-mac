// The Sims 2 launcher: installs the player's copy the first time, then plays it.
//   TheSims2Launcher                 opens it
//   TheSims2Launcher --opens         0 if it can open; no window
//   TheSims2Launcher --shots <dir>   writes one picture per screen, with what this Mac has, and quits (design checks)
import SwiftUI

struct Root: View {
    var body: some View {
        Group {
            switch model.page {
            case .loading: Backdrop(skin: sims2Skin(hasCopy: false))
            case .wizard: Wizard()
            case .launcher: Launcher()
            }
        }
        .frame(width: 860, height: 600)
        .environment(\.locale, Locale(identifier: model.language))
    }
}

@MainActor func makeWindow() -> NSWindow {
    let w = NSWindow(contentRect: .init(x: 0, y: 0, width: 860, height: 600), styleMask: [.titled, .closable, .miniaturizable, .fullSizeContentView],
                     backing: .buffered, defer: false)
    w.title = "The Sims 2"
    w.titleVisibility = .hidden  // the logo says it; VoiceOver still reads the title
    w.titlebarAppearsTransparent = true
    w.appearance = NSAppearance(named: .aqua)
    w.backgroundColor = NSColor(rgb(0x1B2366))
    let host = NSHostingView(rootView: Root())
    host.safeAreaRegions = []
    host.sizingOptions = []
    w.contentView = host
    w.isReleasedWhenClosed = false
    w.center()
    return w
}

/// The standard menu, so Cmd+Q, Cmd+W and Cmd+H work.
@MainActor func makeMenu() -> NSMenu {
    let bar = NSMenu(), app = NSMenu(), window = NSMenu(title: L("sims2.launcher.window"))
    let name = L("sims2.launcher.name")
    app.addItem(withTitle: L("sims2.launcher.menu_hide", name), action: #selector(NSApplication.hide(_:)), keyEquivalent: "h")
    app.addItem(.separator())
    app.addItem(withTitle: L("sims2.launcher.menu_quit", name), action: #selector(NSApplication.terminate(_:)), keyEquivalent: "q")
    window.addItem(withTitle: L("sims2.launcher.menu_minimize"), action: #selector(NSWindow.performMiniaturize(_:)), keyEquivalent: "m")
    window.addItem(withTitle: L("sims2.launcher.menu_close"), action: #selector(NSWindow.performClose(_:)), keyEquivalent: "w")
    for menu in [app, window] { let item = NSMenuItem(); item.submenu = menu; bar.addItem(item) }
    return bar
}

@MainActor final class Delegate: NSObject, NSApplicationDelegate {
    func applicationDidFinishLaunching(_ notification: Notification) {
        let window = makeWindow()
        model.gameWindow = GameWindow(over: window)
        Task {
            await model.open()
            window.makeKeyAndOrderFront(nil)
            NSApp.activate()
        }
    }
    /// Closing the window quits, but not while the game it started is open.
    func applicationShouldTerminateAfterLastWindowClosed(_ app: NSApplication) -> Bool { model.stage != .playing }
    /// What is being copied or prepared keeps what it finished.
    func applicationWillTerminate(_ notification: Notification) { model.stopWork() }
}

@main @MainActor struct Main {
    static func main() {
        let app = NSApplication.shared
        let arguments = CommandLine.arguments
        if let i = arguments.firstIndex(of: "--shots"), i + 1 < arguments.count {
            app.setActivationPolicy(.prohibited)
            Task { await shots(to: arguments[i + 1]); exit(0) }
            app.run()
        }
        // The update asks the new version this before it takes the place of the old one (macky/app_update.hpp).
        if arguments.contains("--opens") {
            app.setActivationPolicy(.prohibited)
            Task { await model.open(); _ = makeWindow(); exit(model.texts.isEmpty || model.page == .loading ? 1 : 0) }
            app.run()
        }
        let delegate = Delegate()
        app.delegate = delegate
        app.setActivationPolicy(.regular)
        app.run()
    }

    private static func shots(to folder: String) async {
        try? FileManager.default.createDirectory(atPath: folder, withIntermediateDirectories: true)
        await model.open()
        await model.scan()
        await model.loadArtForShots()
        let window = makeWindow()
        window.setFrameOrigin(.init(x: -5000, y: -5000))
        window.orderBack(nil)
        func shot(_ name: String) async {
            try? await Task.sleep(for: .milliseconds(250))
            let view = window.contentView!.superview!  // with the title bar
            guard let rep = view.bitmapImageRepForCachingDisplay(in: view.bounds) else { return }
            view.cacheDisplay(in: view.bounds, to: rep)
            try? rep.representation(using: .png, properties: [:])?.write(to: URL(filePath: "\(folder)/\(name).png"))
        }
        model.page = .wizard
        for (n, step) in Step.allCases.enumerated() {
            model.step = step
            await shot(String(format: "%02d-%@", n + 1, step.rawValue))
        }
        model.page = .launcher
        for stage in [Stage.ready, .offline, .gone, .steamClosed, .preparing, .failed] { model.stage = stage; await shot("launcher-\(stage)") }
        model.stage = .ready
        for section in LauncherSection.allCases.dropFirst() { model.section = section; await shot("launcher-\(section.rawValue)") }
        model.showsLegal = true  // the last section is Settings
        await shot("launcher-legal")
    }
}
