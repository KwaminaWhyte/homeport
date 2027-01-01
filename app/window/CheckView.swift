import SwiftUI

/// What a copy of any Windows game is, and what stands between it and this Mac.
struct CheckView: View {
    @ObservedObject var chosen: Chosen
    @ObservedObject var diary: Diary

    var body: some View {
        VStack(spacing: 0) {
            Heading(title: "Check a game", words: "Homeport reads the files. It never runs them, and nothing leaves your Mac.") {
                if chosen.report != nil { Button("Check another") { withAnimation(Motion.settle) { chosen.report = nil } }.buttonStyle(GlassButton(height: 38)) }
            }
            if let report = chosen.report {
                Findings(report: report, chosen: chosen).id(report.id).transition(.opacity.combined(with: .scale(scale: Motion.still ? 1 : 0.97)))
            } else { ask.transition(.opacity) }
        }
    }

    private var ask: some View {
        HStack(alignment: .top, spacing: 24) {
            VStack(spacing: 0) {
                Porthole(size: 210, done: chosen.checking == nil ? 1 : 0, mood: chosen.checking == nil ? .calm : .busy)
                Text(chosen.checking.map { "Reading \($0)" } ?? "Drop any Windows game here").font(Look.title(22)).multilineTextAlignment(.center).lineLimit(2).padding(.top, 24)
                Text(chosen.checking == nil ? "A folder, .zip, .exe, archive or disc image" : "A large game takes a moment").font(.system(size: 14)).foregroundStyle(Look.quiet).padding(.top, 4)
                Button("Choose…") { chosen.chooseCheck() }.buttonStyle(MainButton()).disabled(chosen.checking != nil).padding(.top, 20)
            }
            .frame(maxWidth: .infinity, maxHeight: .infinity)
            if !diary.checks.isEmpty {
                VStack(alignment: .leading, spacing: 8) {
                    Text("Checked before").font(Look.label(13)).foregroundStyle(Look.quiet).padding(.leading, 8)
                    ScrollView {
                        VStack(spacing: 4) {
                            ForEach(diary.checks) { report in
                                Button { withAnimation(Motion.settle) { chosen.report = report } } label: {
                                    HStack(spacing: 12) {
                                        Verdict(report.verdict).mark.font(.system(size: 17))
                                        VStack(alignment: .leading, spacing: 2) {
                                            Text(report.name).font(Look.label(13)).lineLimit(1).truncationMode(.middle)
                                            Text(report.title).font(.system(size: 12)).foregroundStyle(Look.quiet).lineLimit(1)
                                        }
                                        Spacer(minLength: 0)
                                    }
                                    .padding(10).contentShape(Rectangle())
                                }
                                .buttonStyle(Lift())
                                .contextMenu { Button("Remove from This List") { withAnimation(Motion.settle) { diary.forget(report) } } }
                            }
                        }
                    }
                    .scrollBounceBehavior(.basedOnSize)
                }
                .padding(12).frame(width: 290).panel()
            }
        }
        .padding(.horizontal, 28).padding(.bottom, 28)
    }
}

/// How a verdict looks. Never by its color alone.
@MainActor struct Verdict {
    let symbol: String, color: Color, mood: Cat.Mood, words: String
    init(_ verdict: String) {
        switch verdict {
        case "listed": (symbol, color, mood, words) = ("checkmark.circle.fill", .green, .glad, "Ready to add")
        case "maybe": (symbol, color, mood, words) = ("sparkles", .mint, .eager, "Possible")
        case "version": (symbol, color, mood, words) = ("arrow.triangle.branch", .yellow, .puzzled, "Another version")
        case "unpack": (symbol, color, mood, words) = ("shippingbox.fill", .yellow, .busy, "Still packed")
        case "never": (symbol, color, mood, words) = ("lock.fill", Look.coral, .sad, "Locked")
        case "work": (symbol, color, mood, words) = ("hammer.fill", .orange, .busy, "Not yet")
        default: (symbol, color, mood, words) = ("questionmark.circle.fill", Look.quiet, .puzzled, "Nothing found")
        }
    }
    var mark: some View { Image(systemName: symbol).foregroundStyle(color).frame(width: 22) }
}

private struct Findings: View {
    let report: Report
    @ObservedObject var chosen: Chosen

    var body: some View {
        let verdict = Verdict(report.verdict)
        HStack(alignment: .top, spacing: 24) {
            VStack(alignment: .leading, spacing: 0) {
                Porthole(size: 120, mood: verdict.mood)
                if verdict.words != report.title { // a report from an older Homeport has the same words twice
                    Label { Text(verdict.words) } icon: { verdict.mark }.font(Look.label(13)).padding(.top, 22)
                }
                Text(report.title).font(Look.title(27)).fixedSize(horizontal: false, vertical: true).padding(.top, 6).accessibilityAddTraits(.isHeader)
                Text(report.name).font(.system(size: 13)).foregroundStyle(Look.quiet).lineLimit(2).truncationMode(.middle).padding(.top, 3)
                VStack(alignment: .leading, spacing: 9) {
                    ForEach(report.advice, id: \.self) { Text($0).font(.system(size: 14)).lineSpacing(2).fixedSize(horizontal: false, vertical: true) }
                }
                .padding(.top, 16)
                HStack(spacing: 10) {
                    if report.verdict == "listed", let copy = report.copy, let game = chosen.games.first(where: { $0.id == report.game }) {
                        Button(chosen.library.apps[game.id] == nil ? "Add it to Homeport" : "Make it again") { chosen.add(copy, to: game) }.buttonStyle(MainButton())
                    } else if let game = chosen.games.first(where: { $0.id == report.game }) {
                        Button("See \(game.title)") { chosen.open(game) }.buttonStyle(MainButton())
                    }
                    if ["maybe", "version"].contains(report.verdict), let copy = report.copy {
                        Button("Add it to Homeport") { chosen.add(copy) }.buttonStyle(MainButton())
                    }
                    if report.opens == true, let copy = report.copy {
                        Button("Unpack and add it") { chosen.add(copy) }.buttonStyle(MainButton()).help("Unpacks it into a temporary folder. Nothing in it is run.")
                    }
                    Button { copyReport() } label: { Label("Copy report", systemImage: "doc.on.doc") }.buttonStyle(GlassButton())
                }
                .padding(.top, 22)
            }
            .frame(width: 330, alignment: .leading)
            if report.programs.isEmpty && (report.steps?.isEmpty ?? true) && (report.layers?.isEmpty ?? true) { Spacer(minLength: 0) } else {
                ScrollView {
                    VStack(alignment: .leading, spacing: 18) {
                        ForEach(report.programs, id: \.path) { Needs(program: $0) }
                        if let steps = report.steps, !steps.isEmpty {
                            VStack(alignment: .leading, spacing: 8) {
                                Text("How to open it").font(Look.label(12)).foregroundStyle(Look.quiet)
                                ForEach(Array(steps.enumerated()), id: \.offset) { index, step in
                                    Text("\(index + 1). \(step)").font(.system(size: 13)).lineSpacing(2).fixedSize(horizontal: false, vertical: true)
                                }
                            }
                        }
                        if let layers = report.layers, !layers.isEmpty {
                            VStack(alignment: .leading, spacing: 6) {
                                Text("What is inside").font(Look.label(12)).foregroundStyle(Look.quiet)
                                ForEach(layers, id: \.self) { layer in
                                    Text("\(layer.name): \(layer.format)\(layer.tool.isEmpty ? "" : ", \(layer.tool)")")
                                        .font(.system(size: 12)).foregroundStyle(Look.quiet).fixedSize(horizontal: false, vertical: true)
                                }
                            }
                        }
                        if let tools = report.tools, !tools.isEmpty {
                            Text("Free tools: \(tools.joined(separator: ", "))").font(.system(size: 12)).foregroundStyle(Look.quiet)
                        }
                    }
                    .padding(20).frame(maxWidth: .infinity, alignment: .leading)
                }
                .scrollBounceBehavior(.basedOnSize).panel()
            }
        }
        .padding(.horizontal, 28).padding(.bottom, 28)
        .frame(maxWidth: .infinity, maxHeight: .infinity, alignment: .topLeading)
    }

    private func copyReport() {
        NSPasteboard.general.clearContents()
        NSPasteboard.general.setString(report.text, forType: .string)
        chosen.say("The report is on the clipboard")
    }
}

/// One program's parts, those in the way first.
private struct Needs: View {
    let program: Report.Program
    private static let groups = [("never", "Cannot be converted", "lock.fill", Look.coral), ("missing", "Homeport does not have this yet", "xmark.circle.fill", Color.orange),
                                 ("optional", "Not there yet, but the game may do without", "minus.circle", Look.quiet), ("partly", "Works in part", "circle.lefthalf.filled", Color.yellow), ("works", "Works", "checkmark.circle.fill", Color.green)]

    /// What a part is for. The notes for whoever works on Homeport are only in the copied report.
    private static let parts = ["graphics": "Draws the game", "sound": "Plays its sound and music", "input": "Reads the keyboard, mouse or controller", "network": "Goes online", "microphone": "Listens to the microphone",
                                "video": "Plays its films", "system": "A part of Windows it uses", "library": "Another file it is built on", "runtime": "Microsoft's, whose terms do not let Homeport convert it", "mono": "Runs the game's scripts", "engine": "What the game was made with", "code": "Writes its own machine code while the game runs",
                                "protection": "Copy protection", "anti-cheat": "Watches for cheating, only on Windows", "calls": "Things it asks Windows to do"]

    var body: some View {
        VStack(alignment: .leading, spacing: 14) {
            VStack(alignment: .leading, spacing: 2) {
                Text(program.name).font(Look.title(18))
                Text([program.machine, program.engine, ByteCountFormatter.string(fromByteCount: Int64(program.size), countStyle: .file)].filter { !$0.isEmpty }.joined(separator: ", "))
                    .font(.system(size: 13)).foregroundStyle(Look.quiet)
            }
            ForEach(Self.groups, id: \.0) { state, title, symbol, color in
                let found = program.found.filter { $0.state == state }
                if !found.isEmpty {
                    VStack(alignment: .leading, spacing: 9) {
                        Text(title).font(Look.label(12)).foregroundStyle(Look.quiet)
                        ForEach(found, id: \.self) { need in
                            HStack(alignment: .firstTextBaseline, spacing: 10) {
                                Image(systemName: symbol).foregroundStyle(color).font(.system(size: 13)).frame(width: 16).accessibilityHidden(true)
                                VStack(alignment: .leading, spacing: 1) {
                                    Text(need.what).font(Look.label(14))
                                    if let part = Self.parts[need.kind] { Text(part).font(.system(size: 12)).foregroundStyle(Look.quiet) }
                                }
                            }
                        }
                    }
                }
            }
        }
    }
}
