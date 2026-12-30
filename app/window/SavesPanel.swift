import SwiftUI

/// What one game has saved, and copies of it to go back to.
struct SavesPanel: View {
    let game: Game
    @ObservedObject var chosen: Chosen
    @State private var files: [Saves.File]?
    @State private var backups: [Saves.Backup] = []
    @State private var busy = false
    @State private var restoring: Saves.Backup?
    @State private var starting = false

    private var saves: Saves { Saves(game.id, app: chosen.library.apps[game.id], support: chosen.library.support) }
    private var playing: Bool { chosen.running.contains(game.id) }

    var body: some View {
        ScrollView {
            VStack(alignment: .leading, spacing: 24) {
                VStack(alignment: .leading, spacing: 12) {
                    HStack(spacing: 10) {
                        VStack(alignment: .leading, spacing: 2) {
                            Text("Now").font(Look.title(17)).accessibilityAddTraits(.isHeader)
                            Text(summary).font(.system(size: 13)).foregroundStyle(Look.quiet)
                        }
                        Spacer(minLength: 0)
                        Button { NSWorkspace.shared.activateFileViewerSelecting([saves.place]) } label: { Image(systemName: "folder") }
                            .buttonStyle(GlassButton(height: 36, round: true)).help("Show in Finder").accessibilityLabel("Show in Finder").disabled(files?.isEmpty != false)
                        Button("Back up now") { run("Backed up") { try $0.backUp() } }.buttonStyle(MainButton()).fixedSize().disabled(files?.isEmpty != false || busy)
                    }
                    if let files, !files.isEmpty {
                        VStack(spacing: 7) {
                            ForEach(files.prefix(6)) { file in
                                HStack {
                                    Text((file.path.hasPrefix("game/") ? String(file.path.dropFirst(5)) : file.path)).lineLimit(1).truncationMode(.middle)
                                    Spacer(minLength: 12)
                                    Text("\(size(file.size)), \(file.date.formatted(.relative(presentation: .named)))").foregroundStyle(Look.quiet).lineLimit(1)
                                }
                                .font(.system(size: 13))
                            }
                            if files.count > 6 { Text("and \(files.count - 6) more").font(.system(size: 13)).foregroundStyle(Look.quiet).frame(maxWidth: .infinity, alignment: .leading) }
                        }
                        .padding(14).background(Color.white.opacity(0.06), in: RoundedRectangle(cornerRadius: 14, style: .continuous))
                    }
                }
                VStack(alignment: .leading, spacing: 12) {
                    Text("Backups").font(Look.title(17)).accessibilityAddTraits(.isHeader)
                    if backups.isEmpty { Text("None yet. A backup is a copy of everything above that you can go back to.").font(.system(size: 13)).foregroundStyle(Look.quiet) }
                    ForEach(backups) { backup in
                        HStack(spacing: 12) {
                            Image(systemName: "clock.arrow.circlepath").foregroundStyle(Look.quiet).font(.system(size: 17))
                            VStack(alignment: .leading, spacing: 2) {
                                Text(backup.date.formatted(date: .abbreviated, time: .shortened)).font(Look.label(14))
                                Text((backup.note.isEmpty ? "" : "\(backup.note), ") + "\(count(backup.files)), \(size(backup.size))").font(.system(size: 12)).foregroundStyle(Look.quiet).lineLimit(1)
                            }
                            Spacer(minLength: 0)
                            Button("Go back") { restoring = backup }.buttonStyle(GlassButton(height: 32)).fixedSize().disabled(busy || playing)
                            Menu {
                                Button("Show in Finder") { NSWorkspace.shared.activateFileViewerSelecting([backup.folder]) }
                                Button("Move to Trash", role: .destructive) { NSWorkspace.shared.recycle([backup.folder]) { _, _ in Task { @MainActor in await look() } } }
                            } label: { Image(systemName: "ellipsis") }.menuStyle(.button).menuIndicator(.hidden).buttonStyle(GlassButton(height: 32, round: true)).accessibilityLabel("More")
                        }
                        .transition(.opacity)
                    }
                }
                CopiesPanel(game: game, chosen: chosen, keeper: chosen.keeper) { await look() }
                HStack(spacing: 16) {
                    Text(playing ? "Close the game to go back to a backup or start again." : "Start again puts the game back to how it was when it was made. What you have now is backed up first.")
                        .font(.system(size: 12)).foregroundStyle(Look.quiet).fixedSize(horizontal: false, vertical: true)
                    Spacer(minLength: 0)
                    Button("Start again…") { starting = true }.buttonStyle(GlassButton(height: 34)).disabled(files?.isEmpty != false || busy || playing)
                }
            }
            .padding(22).animation(Motion.settle, value: backups)
        }
        .scrollBounceBehavior(.basedOnSize)
        .task { await look() }
        .onChange(of: playing) { Task { await look() } }
        .confirmationDialog("Go back to the save from \(restoring?.date.formatted(date: .abbreviated, time: .shortened) ?? "")?", isPresented: Binding(get: { restoring != nil }, set: { if !$0 { restoring = nil } }), presenting: restoring) { backup in
            Button("Go back to it") { run("Your saves are back") { try $0.restore(backup) } }
        } message: { _ in Text("What you have now is backed up first, so you can change your mind.") }
        .confirmationDialog("Start \(game.title) again from the beginning?", isPresented: $starting) {
            Button("Start again", role: .destructive) { run("\(game.title) is as good as new") { try $0.startAgain() } }
        } message: { Text("Your saves, scores and options are backed up first, then taken out of the game.") }
    }

    private var summary: String {
        guard let files else { return "Looking…" }
        return files.isEmpty ? "Nothing saved yet. It shows up here after you play." : "\(count(files.count)), \(size(files.reduce(0) { $0 + $1.size })), last changed \(files[0].date.formatted(.relative(presentation: .named)))"
    }
    private func count(_ n: Int) -> String { n == 1 ? "1 file" : "\(n) files" }
    private func size(_ bytes: Int) -> String { ByteCountFormatter.string(fromByteCount: Int64(bytes), countStyle: .file) }

    private func look() async {
        let saves = saves
        let found = await Task.detached { (saves.files(), saves.backups()) }.value
        (files, backups) = found
    }
    private func run(_ after: String, _ what: @escaping @Sendable (Saves) throws -> Void) {
        let saves = saves
        guard !busy else { return }
        busy = true
        Task {
            do {
                try await Task.detached { try what(saves) }.value
                chosen.say(after)
                Touch.done()
            } catch { chosen.problem = error.localizedDescription }
            await look()
            busy = false
        }
    }
}
