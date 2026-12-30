import SwiftUI

/// On a game's Saves page: the copies in the folder that the player picked.
struct CopiesPanel: View {
    let game: Game
    @ObservedObject var chosen: Chosen
    @ObservedObject var keeper: Keeper
    let changed: () async -> Void
    @State private var copies: [Copies.Copy]?
    @State private var broken = 0
    @State private var busy = false
    @State private var restoring: Copies.Copy?
    @State private var all = false

    private var playing: Bool { chosen.running.contains(game.id) }

    var body: some View {
        VStack(alignment: .leading, spacing: 12) {
            HStack(spacing: 10) {
                VStack(alignment: .leading, spacing: 2) {
                    Text("Copies elsewhere").font(Look.title(17)).accessibilityAddTraits(.isHeader)
                    Text(summary).font(.system(size: 13)).foregroundStyle(Look.quiet).fixedSize(horizontal: false, vertical: true)
                }
                Spacer(minLength: 0)
                if keeper.folder != nil {
                    Button("Copy now") { copy() }.buttonStyle(GlassButton(height: 36)).fixedSize().disabled(busy || playing).help(playing ? "Close the game first" : "Copy this game's saves to the folder")
                }
            }
            CopiesFolder(keeper: keeper)
            if let trouble = keeper.troubles[game.id] {
                Label { Text(trouble).fixedSize(horizontal: false, vertical: true) } icon: { Image(systemName: "exclamationmark.triangle.fill").foregroundStyle(Look.coral) }
                    .font(.system(size: 13)).padding(12).frame(maxWidth: .infinity, alignment: .leading)
                    .background(Look.coral.opacity(0.14), in: RoundedRectangle(cornerRadius: 14, style: .continuous)).textSelection(.enabled)
            }
            if keeper.folder != nil, let copies {
                ForEach(all ? copies : Array(copies.prefix(3))) { copy in
                    HStack(spacing: 12) {
                        Image(systemName: "externaldrive").foregroundStyle(Look.quiet).font(.system(size: 17)).accessibilityHidden(true)
                        VStack(alignment: .leading, spacing: 2) {
                            Text(copy.date.formatted(date: .abbreviated, time: .shortened)).font(Look.label(14))
                            Text("\(copy.files.count == 1 ? "1 file" : "\(copy.files.count) files"), \(ByteCountFormatter.string(fromByteCount: Int64(copy.size), countStyle: .file))").font(.system(size: 12)).foregroundStyle(Look.quiet)
                        }
                        Spacer(minLength: 0)
                        Button("Go back") { restoring = copy }.buttonStyle(GlassButton(height: 32)).fixedSize().disabled(busy || playing)
                            .accessibilityLabel("Go back to the copy from \(copy.date.formatted(date: .abbreviated, time: .shortened))")
                        Button { NSWorkspace.shared.activateFileViewerSelecting([copy.folder]) } label: { Image(systemName: "folder") }
                            .buttonStyle(GlassButton(height: 32, round: true)).help("Show in Finder").accessibilityLabel("Show in Finder")
                    }
                    .transition(.opacity)
                }
                if copies.count > 3 { Button(all ? "Show fewer" : "Show all \(copies.count)") { withAnimation(Motion.settle) { all.toggle() } }.buttonStyle(GlassButton(height: 30)) }
                if broken > 0 {
                    Text("\(broken == 1 ? "1 folder there is" : "\(broken) folders there are") not a whole copy and \(broken == 1 ? "is" : "are") left out. If this is iCloud Drive, files may still be on their way.")
                        .font(.system(size: 12)).foregroundStyle(Look.quiet).fixedSize(horizontal: false, vertical: true)
                }
            }
        }
        .animation(Motion.settle, value: copies).animation(Motion.settle, value: keeper.folder).animation(Motion.settle, value: keeper.troubles)
        .task(id: "\(keeper.folder?.path ?? "") \(keeper.made)") { await look() }
        .confirmationDialog("Go back to the copy from \(restoring?.date.formatted(date: .abbreviated, time: .shortened) ?? "")?", isPresented: Binding(get: { restoring != nil }, set: { if !$0 { restoring = nil } }), presenting: restoring) { copy in
            Button("Go back to it") { back(copy) }
        } message: { _ in Text("What you have now is backed up first, so you can change your mind.") }
    }

    private var summary: String {
        guard keeper.folder != nil else { return "In case this Mac is lost or broken. Pick a folder on another disk, or in iCloud Drive." }
        guard let copies else { return "Looking…" }
        if copies.isEmpty { return keeper.troubles[game.id] == nil ? "None yet in this folder." : "The last try did not work." }
        return "Last copied \(copies[0].date.formatted(.relative(presentation: .named))). The last \(Copies.most) are kept."
    }

    private func look() async {
        guard let there = keeper.copies(game.id) else { copies = nil; return }
        (copies, broken) = await Task.detached { there.all() }.value
    }
    private func copy() {
        let before = keeper.made
        busy = true
        Task {
            await keeper.copy([game.id]).value
            if keeper.troubles[game.id] == nil { chosen.say(keeper.made == before ? "Nothing new to copy" : "Copied"); Touch.done() }
            await look()
            busy = false
        }
    }
    private func back(_ copy: Copies.Copy) {
        guard let there = keeper.copies(game.id), !busy else { return }
        busy = true
        Task {
            do {
                try await Task.detached { try there.restore(copy) }.value
                chosen.say("Your saves are back")
                Touch.done()
            } catch { chosen.problem = error.localizedDescription }
            await look()
            await changed()
            busy = false
        }
    }
}

/// The folder itself and the switch, for every game. Also in Homeport's settings.
struct CopiesFolder: View {
    @ObservedObject var keeper: Keeper
    var hint = "" // while there is no folder

    var body: some View {
        if let folder = keeper.folder {
            VStack(alignment: .leading, spacing: 12) {
                HStack(spacing: 12) {
                    Image(systemName: "folder.fill").foregroundStyle(Look.quiet).accessibilityHidden(true)
                    Text((folder.path as NSString).abbreviatingWithTildeInPath).font(.system(size: 13)).lineLimit(1).truncationMode(.middle).help(folder.path)
                    Spacer(minLength: 8)
                    Menu {
                        Button("Show in Finder") { NSWorkspace.shared.open(folder) }
                        Button("Another Folder…") { keeper.choose() }
                        Button("Stop Copying") { keeper.use(nil) }
                    } label: { Image(systemName: "ellipsis") }
                        .menuStyle(.button).menuIndicator(.hidden).buttonStyle(GlassButton(height: 32, round: true)).fixedSize().accessibilityLabel("Change the folder")
                }
                HStack(spacing: 16) {
                    VStack(alignment: .leading, spacing: 2) {
                        Text("Copy after each play").font(.system(size: 14))
                        Text("For every game. What you play while Homeport is closed is copied when it opens again.").font(.system(size: 12)).foregroundStyle(Look.quiet).fixedSize(horizontal: false, vertical: true)
                    }
                    Spacer(minLength: 0)
                    Toggle("Copy after each play", isOn: $keeper.after).labelsHidden().toggleStyle(.switch)
                }
            }
            .padding(14).background(Color.white.opacity(0.06), in: RoundedRectangle(cornerRadius: 14, style: .continuous))
        } else {
            if !hint.isEmpty { Text(hint).font(.system(size: 13)).foregroundStyle(Look.quiet).fixedSize(horizontal: false, vertical: true) }
            Button("Choose a folder…") { keeper.choose() }.buttonStyle(GlassButton(height: 36))
        }
    }
}
