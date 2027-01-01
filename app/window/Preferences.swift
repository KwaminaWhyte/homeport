import SwiftUI

/// Homeport's own settings: where games are, what they take, what is due, and who made the parts.
struct Preferences: View {
    @ObservedObject var library: Library
    @ObservedObject var chosen: Chosen
    var height: CGFloat = 620
    @State private var sizes: [String: (app: Int, data: Int)] = [:]
    @State private var kept = 0
    @State private var unpacked = 0
    @State private var moving = false
    @State private var licence: URL?
    @AppStorage("muteWaiting") private var muteWaiting = false

    var body: some View {
        ScrollView {
            VStack(alignment: .leading, spacing: 26) {
                part("Games folder") {
                    HStack(spacing: 12) {
                        Image(systemName: "folder.fill").foregroundStyle(Look.quiet)
                        Text((library.folder.path as NSString).abbreviatingWithTildeInPath).lineLimit(1).truncationMode(.middle).textSelection(.enabled)
                        Spacer(minLength: 8)
                        Button("Show") { NSWorkspace.shared.open(library.folder) }.buttonStyle(GlassButton(height: 32))
                        Button("Change…") { choose() }.buttonStyle(GlassButton(height: 32)).disabled(chosen.works.current != nil || !chosen.running.isEmpty || moving)
                    }
                    quiet("Games already made move with it.")
                }
                part("Library") {
                    HStack(alignment: .center, spacing: 16) {
                        VStack(alignment: .leading, spacing: 2) {
                            Text("Games still to add in black and white")
                            quiet("Games whose app you have not made yet lose their colour, so the ones you can play stand out.")
                        }
                        Spacer(minLength: 0)
                        Toggle("Games still to add in black and white", isOn: $muteWaiting).labelsHidden().toggleStyle(.switch)
                    }
                }
                part("Copies of your saves") {
                    CopiesFolder(keeper: chosen.keeper, hint: "Homeport can copy the saves of all games to another disk or to iCloud Drive.")
                }
                part("Menu bar") { MenuBarChoice() }
                part("Making games") { WorkloadRows(workload: $library.workload) }
                part("Disk space") {
                    let games = library.games.filter { sizes[$0.id] != nil }.sorted { total($0) > total($1) }, most = games.map(total).max() ?? 1
                    if games.isEmpty { quiet("No games yet.") }
                    ForEach(games) { game in
                        VStack(alignment: .leading, spacing: 5) {
                            HStack { Text(game.title); Spacer(); Text(words(total(game))).foregroundStyle(Look.quiet).monospacedDigit() }
                            GeometryReader { room in Capsule().fill(Color.white.opacity(0.1)).overlay(alignment: .leading) { Capsule().fill(game.color.blended(with: Look.cream, by: 0.25)).frame(width: max(room.size.width * Double(total(game)) / Double(max(most, 1)), 4)) } }.frame(height: 6)
                        }
                        .accessibilityElement(children: .combine)
                    }
                    if kept > 0 { HStack { Text("Backups of saves"); Spacer(); Text(words(kept)).foregroundStyle(Look.quiet) } }
                    Rectangle().fill(Look.edge).frame(height: 1)
                    HStack(spacing: 12) {
                        VStack(alignment: .leading, spacing: 2) {
                            Text("Keep unpacked games")
                            quiet("Making a game again then skips the unpacking. They take 30 GB at most, and go by themselves when your disk is nearly full.")
                        }
                        Spacer(minLength: 0)
                        Toggle("Keep unpacked games", isOn: Binding(get: { library.keepsUnpacked }, set: { library.keepsUnpacked = $0 })).labelsHidden().toggleStyle(.switch)
                    }
                    if unpacked > 0 {
                        HStack {
                            Text("Unpacked games")
                            Spacer()
                            Text(words(unpacked)).foregroundStyle(Look.quiet).monospacedDigit()
                            Button("Remove") { clear() }.buttonStyle(GlassButton(height: 32)).disabled(chosen.works.current != nil).help("Your games and their saves stay")
                        }
                    }
                }
                part("Updates") {
                    let old = library.games.filter { library.apps[$0.id] != nil && library.age($0).again }
                    if old.isEmpty { quiet(library.apps.isEmpty ? "Games you add are always made with this Homeport's newest parts." : "Every game was made with this Homeport's newest parts.") } else {
                        quiet("These were made earlier, with other parts of Homeport. They go on playing as they are. Converting one again gives it the fixes made since, and does not promise that it plays better. Saves and settings are kept.")
                        ForEach(old) { game in
                            HStack {
                                Text(game.title)
                                Spacer()
                                Button(chosen.renewing(game)) { chosen.renew(game) }
                                    .buttonStyle(GlassButton(height: 32)).disabled(chosen.works.has(game.id) || chosen.running.contains(game.id))
                            }
                        }
                    }
                }
                part("Licences") {
                    quiet("Homeport is built with these. Each game's app carries them too.")
                    FlowRow { ForEach(licences, id: \.self) { file in Button(name(file)) { licence = file }.buttonStyle(GlassButton(height: 30)) } }
                }
                HStack {
                    quiet(Self.version(Bundle.main.infoDictionary ?? [:])).textSelection(.enabled)
                    Spacer()
                    Button("Show the welcome again") { withAnimation(Motion.settle) { chosen.welcoming = true } }.buttonStyle(GlassButton(height: 32))
                }
            }
            .font(.system(size: 14)).padding(28)
        }
        .frame(width: 560, height: height)
        .foregroundStyle(Look.cream).preferredColorScheme(.dark)
        .background { OnTop() }
        .behindWindow(Rectangle().fill(.ultraThinMaterial).overlay(Look.ink.opacity(0.6)))
        .task(id: library.apps) { await measure() }
        .sheet(item: Binding(get: { licence.map(Paper.init) }, set: { licence = $0?.file })) { paper in
            VStack(alignment: .trailing, spacing: 14) {
                ScrollView { Text((try? String(contentsOf: paper.file, encoding: .utf8)) ?? "").font(.system(size: 11, design: .monospaced)).textSelection(.enabled).frame(maxWidth: .infinity, alignment: .leading) }
                Button("Done") { licence = nil }.buttonStyle(MainButton()).keyboardShortcut(.defaultAction)
            }
            .padding(22).frame(width: 620, height: 520).foregroundStyle(Look.cream)
        }
    }

    /// "Homeport 0.1.2" for a release. Any other build also says that it is one, and its commit, so that a report tells what was run.
    static func version(_ info: [String: Any]) -> String {
        let name = "Homeport \(info["CFBundleShortVersionString"] as? String ?? "")"
        guard info["HomeportDevelopment"] as? Bool == true else { return name }
        return "\(name), development build\((info["HomeportCommit"] as? String).map { " \($0)" } ?? "")"
    }

    private struct Paper: Identifiable { let file: URL; var id: URL { file } }
    private var licences: [URL] {
        ((try? FileManager.default.contentsOfDirectory(at: library.parts.appendingPathComponent("licences"), includingPropertiesForKeys: nil)) ?? []).filter { $0.pathExtension == "txt" }.sorted { $0.lastPathComponent.lowercased() < $1.lastPathComponent.lowercased() }
    }

    private func part<Content: View>(_ title: String, @ViewBuilder _ content: () -> Content) -> some View {
        VStack(alignment: .leading, spacing: 12) {
            Text(title).font(Look.title(18)).accessibilityAddTraits(.isHeader)
            VStack(alignment: .leading, spacing: 12, content: content).padding(16).frame(maxWidth: .infinity, alignment: .leading).panel(18)
        }
    }
    private func name(_ file: URL) -> String {
        let words = file.deletingPathExtension().lastPathComponent.replacingOccurrences(of: "-", with: " ")
        return words.prefix(1).uppercased() + words.dropFirst()
    }
    private func quiet(_ text: String) -> some View { Text(text).font(.system(size: 13)).foregroundStyle(Look.quiet).fixedSize(horizontal: false, vertical: true) }
    private func words(_ bytes: Int) -> String { ByteCountFormatter.string(fromByteCount: Int64(bytes), countStyle: .file) }
    private func total(_ game: Game) -> Int { sizes[game.id].map { $0.app + $0.data } ?? 0 }

    private func choose() {
        let panel = NSOpenPanel()
        panel.canChooseDirectories = true
        panel.canChooseFiles = false
        panel.canCreateDirectories = true
        panel.message = "Choose where Homeport keeps your games."
        panel.prompt = "Use This Folder"
        guard panel.runModal() == .OK, let folder = panel.url else { return }
        moving = true
        let left = library.use(folder)
        moving = false
        if !left.isEmpty { chosen.problem = "These could not be moved and are still in the old folder: \(left.joined(separator: ", "))." }
    }

    private func clear() {
        let folder = library.unpacked
        Task {
            do { try await Task.detached { try FileManager.default.removeItem(at: folder) }.value } catch { chosen.problem = "They could not be removed. \(error.localizedDescription)" }
            await measure()
        }
    }

    private func measure() async {
        let apps = library.apps, support = library.support, ids = library.games.map(\.id), place = library.unpacked
        let found = await Task.detached { () -> ([String: (app: Int, data: Int)], Int, Int) in
            func size(_ folder: URL) -> Int {
                (FileManager.default.enumerator(at: folder, includingPropertiesForKeys: [.totalFileAllocatedSizeKey])?.compactMap { $0 as? URL } ?? []).reduce(0) { $0 + ((try? $1.resourceValues(forKeys: [.totalFileAllocatedSizeKey]))?.totalFileAllocatedSize ?? 0) }
            }
            var out: [String: (app: Int, data: Int)] = [:]
            for id in ids {
                let one = (app: apps[id].map(size) ?? 0, data: size(support.appendingPathComponent(id)))
                if one.app + one.data > 0 { out[id] = one }
            }
            return (out, size(support.appendingPathComponent("Homeport/Saves")), size(place))
        }.value
        (sizes, kept, unpacked) = found
    }
}

/// Keeps the window that it is in above the others, so that a click into the library does not hide the settings behind it.
struct OnTop: NSViewRepresentable {
    func makeNSView(context: Context) -> Watcher { Watcher() }
    func updateNSView(_ view: Watcher, context: Context) {}

    final class Watcher: NSView {
        override func hitTest(_ point: NSPoint) -> NSView? { nil }
        override func viewDidMoveToWindow() {
            super.viewDidMoveToWindow()
            window?.level = .floating
        }
    }
}

/// One after the other, onto the next line when a line is full.
struct FlowRow: Layout {
    var gap: CGFloat = 8
    func sizeThatFits(proposal: ProposedViewSize, subviews: Subviews, cache: inout ()) -> CGSize { place(subviews, proposal.width ?? .infinity).size }
    func placeSubviews(in box: CGRect, proposal: ProposedViewSize, subviews: Subviews, cache: inout ()) {
        for (view, at) in zip(subviews, place(subviews, box.width).places) { view.place(at: CGPoint(x: box.minX + at.x, y: box.minY + at.y), proposal: .unspecified) }
    }
    private func place(_ views: Subviews, _ width: CGFloat) -> (places: [CGPoint], size: CGSize) {
        var at = CGPoint.zero, places: [CGPoint] = [], tall: CGFloat = 0, wide: CGFloat = 0
        for size in views.map({ $0.sizeThatFits(.unspecified) }) {
            if at.x > 0, at.x + size.width > width { at = CGPoint(x: 0, y: at.y + tall + gap); tall = 0 }
            places.append(at)
            at.x += size.width + gap
            wide = max(wide, at.x - gap)
            tall = max(tall, size.height)
        }
        return (places, CGSize(width: wide, height: at.y + tall))
    }
}
