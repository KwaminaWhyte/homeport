import AppKit
import QuartzCore
import SwiftUI

/// speed.sh: how long the window is busy when the player goes from page to page. Its window is there for the system, wholly clear and out
/// of the pointer's way, so that springs run as they do for a player. A step is smooth when the main thread never holds a picture up for long.
@main struct Speed {
    @MainActor static func main() {
        let most = CommandLine.arguments.dropFirst().first.flatMap(Double.init) // milliseconds; without it nothing fails
        NSApplication.shared.setActivationPolicy(.prohibited)
        NSApplication.shared.finishLaunching()
        let began = CACurrentMediaTime()
        let library = Library(), maker = Maker(library)
        let chosen = Chosen(library, maker, Works(library, maker, Diary(library.own)))
        chosen.welcoming = false
        let window = NSWindow(contentRect: CGRect(x: 40, y: 40, width: 1180, height: 780), styleMask: [.borderless], backing: .buffered, defer: false)
        window.alphaValue = 0
        window.ignoresMouseEvents = true
        window.contentView = NSHostingView(rootView: MainView(library: library, maker: maker, chosen: chosen).frame(width: 1180, height: 780))
        window.orderFrontRegardless()
        let meter = Meter(window)
        print("\(library.apps.count) of \(library.games.count) games are there")
        meter.rest(1.5)
        print(String(format: "started in %.0f ms, with the longest hold of %.0f ms", (meter.firstDrawn - began) * 1000, meter.longest))
        var worst = 0.0
        func step(_ name: String, _ act: () -> Void) {
            meter.begin()
            act()
            meter.rest(1.0)
            print(meter.line(name))
            worst = max(worst, meter.longest)
        }
        meter.rest(3)
        step("nothing, in the library") {}
        // The first time is what a player meets after a start; later ones have what the first one prepared.
        let ready = chosen.games.filter { library.apps[$0.id] != nil }, some = [ready[0], ready[ready.count / 2], ready[ready.count - 1]]
        for (round, game) in (some + some).enumerated() {
            let time = round < some.count ? "first" : "again"
            step("\(time): open \(game.id)") { chosen.open(game, from: UnitPoint(x: 0.3, y: 0.6)) }
            if round == 0 { meter.rest(1.5); step("nothing, on a game's page") {} }
            if round == 0 { step("\(time): its settings") { withAnimation(Motion.settle) { chosen.tab = .settings } }; step("\(time): back to play") { withAnimation(Motion.settle) { chosen.tab = .play } } }
            step("\(time): next game") { chosen.step(chosen.hasNext ? 1 : -1) }
            step("\(time): library") { chosen.go(.library) }
        }
        step("back from another app") { library.refresh() }
        step("activity") { chosen.go(.activity) }
        step("library") { chosen.go(.library) }
        guard let most else { return }
        guard worst <= most else { print(String(format: "FAILED  a step held the window for %.0f ms, and %.0f ms are allowed", worst, most)); exit(1) }
        print("ok      no step held the window for more than \(Int(most)) ms")
    }

    /// What the main thread does between two rests of its run loop, and how many pictures the screen could show meanwhile.
    @MainActor final class Meter: NSObject {
        private var woke = 0.0, spans: [Double] = [], beats: [Double] = [], start = 0.0
        private(set) var firstDrawn = 0.0
        private var link: CADisplayLink?, watcher: CFRunLoopObserver?

        init(_ window: NSWindow) {
            super.init()
            woke = CACurrentMediaTime()
            start = woke
            let all = CFRunLoopActivity.beforeWaiting.rawValue | CFRunLoopActivity.afterWaiting.rawValue
            watcher = CFRunLoopObserverCreateWithHandler(nil, all, true, .max) { [weak self] _, what in
                MainActor.assumeIsolated {
                    guard let self else { return }
                    let now = CACurrentMediaTime()
                    if what == .afterWaiting { self.woke = now } else if self.woke > 0 {
                        self.spans.append(now - self.woke)
                        self.woke = 0
                        if self.firstDrawn == 0 { self.firstDrawn = now }
                    }
                }
            }
            CFRunLoopAddObserver(CFRunLoopGetMain(), watcher, .commonModes)
            link = window.displayLink(target: self, selector: #selector(beat))
            link?.add(to: .main, forMode: .common)
        }
        @objc private func beat(_ link: CADisplayLink) { beats.append(CACurrentMediaTime()) }

        func stop() { link?.invalidate(); CFRunLoopRemoveObserver(CFRunLoopGetMain(), watcher, .commonModes) }
        func begin() { spans = []; beats = []; start = CACurrentMediaTime(); woke = start }
        func rest(_ seconds: Double) {
            let end = Date().addingTimeInterval(seconds)
            while Date() < end { RunLoop.main.run(mode: .default, before: end) }
        }
        var longest: Double { (spans.max() ?? 0) * 1000 }
        var pictures: Int { beats.count }
        var late: Int { zip([start] + beats, beats).filter { $1 - $0 > 0.025 }.count }
        func line(_ name: String) -> String {
            return name.padding(toLength: 32, withPad: " ", startingAt: 0)
                + String(format: "longest hold %5.0f ms   busy %5.0f ms   %3d pictures, %2d of them late", longest, spans.reduce(0, +) * 1000, pictures, late)
        }
    }
}
