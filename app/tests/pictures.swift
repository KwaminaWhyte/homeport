import AppKit
import SwiftUI

/// pictures.sh: draws Homeport's screens into PNG files without a window on the screen, to look at them after a change.
@main struct Pictures {
    @MainActor static func main() {
        let out = URL(fileURLWithPath: CommandLine.arguments[1])
        NSApplication.shared.setActivationPolicy(.prohibited)
        save(Moods().environment(Pointer()), CGSize(width: 1240, height: 230), out.appendingPathComponent("moods.png"))
        let library = Library(), maker = Maker(library)
        let works = Works(library, maker, Diary(FileManager.default.temporaryDirectory.appendingPathComponent(UUID().uuidString)))
        let chosen = Chosen(library, maker, works)
        for file in CommandLine.arguments.dropFirst(2) { // a report as `make_game.py check` prints it
            struct Line: Decodable { let checked: Report }
            guard let data = try? Data(contentsOf: URL(fileURLWithPath: file)), let line = try? JSONDecoder().decode(Line.self, from: data) else { print("not a report: \(file)"); exit(1) }
            chosen.report = line.checked
            let name = URL(fileURLWithPath: file).deletingPathExtension().lastPathComponent
            save(CheckView(chosen: chosen, diary: chosen.diary).background(Color(red: 0.07, green: 0.045, blue: 0.11)).environment(Pointer()),
                 CGSize(width: 1080, height: 860), out.appendingPathComponent("check-\(name).png"))
        }
    }

    struct Moods: View {
        var body: some View {
            HStack(spacing: 20) {
                ForEach(Cat.Mood.allCases, id: \.self) { mood in
                    VStack(spacing: 12) {
                        Porthole(size: 140, mood: mood, alive: false)
                        Text("\(mood)").font(Look.label(14))
                    }
                }
            }
            .frame(maxWidth: .infinity, maxHeight: .infinity).background(Color(red: 0.07, green: 0.045, blue: 0.11))
        }
    }

    @MainActor static func save(_ view: some View, _ size: CGSize, _ file: URL) {
        let window = NSWindow(contentRect: CGRect(origin: .zero, size: size), styleMask: [.borderless], backing: .buffered, defer: false)
        window.appearance = NSAppearance(named: .darkAqua)
        let host = NSHostingView(rootView: view.frame(width: size.width, height: size.height).preferredColorScheme(.dark))
        window.contentView = host
        host.layoutSubtreeIfNeeded()
        RunLoop.main.run(until: Date().addingTimeInterval(0.6)) // springs settle
        guard let picture = host.bitmapImageRepForCachingDisplay(in: host.bounds) else { print("no picture"); exit(1) }
        host.cacheDisplay(in: host.bounds, to: picture)
        try! picture.representation(using: .png, properties: [:])!.write(to: file)
        print(file.path)
    }
}
