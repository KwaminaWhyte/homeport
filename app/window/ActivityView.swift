import SwiftUI

/// What is being made, what waits, and how the others went.
struct ActivityView: View {
    @ObservedObject var chosen: Chosen
    @ObservedObject var works: Works
    @ObservedObject var maker: Maker
    @ObservedObject var diary: Diary
    @ObservedObject var times: Times
    @State private var open: UUID?
    @State var freezes: [Freeze] = []
    @State var reading: String?

    var body: some View {
        let now = diary.jobs.first { $0.state == .making }, waiting = works.waiting, over = diary.jobs.filter(\.over)
        VStack(spacing: 0) {
            Heading(title: "Activity", words: now == nil ? "Nothing is being made right now" : waiting.isEmpty ? "Making one game" : "Making one game, \(waiting.count) waiting") {
                if !over.isEmpty { Button("Clear finished") { withAnimation(Motion.settle) { works.clear() } }.buttonStyle(GlassButton(height: 38)) }
            }
            if diary.jobs.isEmpty && freezes.isEmpty && times.all.isEmpty { nothing } else {
                ScrollView {
                    VStack(alignment: .leading, spacing: 24) {
                        if let now { current(now).transition(.opacity) }
                        section("Next", waiting)
                        section("Before", over)
                        PlaytimePanel(chosen: chosen, times: times)
                        playing
                    }
                    .padding(.horizontal, 28).padding(.top, 14).padding(.bottom, 34)
                    .animation(Motion.settle, value: diary.jobs).animation(Motion.settle, value: freezes)
                }
                .fading()
            }
        }
        .task(id: chosen.running) { // a game writes it down at once, so look now and then while one is open
            repeat {
                await look()
                try? await Task.sleep(for: .seconds(5))
            } while !Task.isCancelled && !chosen.running.isEmpty
        }
    }

    // -- Times that a game did not answer

    private func look() async {
        let games = chosen.games.map(\.id), support = chosen.library.support
        let found = await Task.detached { Freeze.all(games, support) }.value
        if !Task.isCancelled, found != freezes { withAnimation(Motion.settle) { freezes = found } }
    }

    @ViewBuilder private var playing: some View {
        if !freezes.isEmpty {
            VStack(alignment: .leading, spacing: 8) {
                HStack {
                    Text("While playing").font(Look.label(13)).foregroundStyle(Look.quiet).accessibilityAddTraits(.isHeader)
                    Spacer()
                    Button("Clear") {
                        for game in Set(freezes.map(\.game)) { Freeze.forget(game, chosen.library.support) }
                        withAnimation(Motion.settle) { freezes = [] }
                    }
                    .buttonStyle(GlassButton(height: 28)).accessibilityLabel("Clear what happened while playing")
                }
                .padding(.leading, 6)
                VStack(spacing: 0) {
                    ForEach(freezes) { freeze in
                        row(freeze)
                        if freeze.id != freezes.last?.id { Rectangle().fill(Look.edge).frame(height: 1).padding(.leading, 78) }
                    }
                }
                .panel()
                Text("A long load looks the same as a game that is stuck. If it keeps happening in one place, the details help to find out why.")
                    .font(.system(size: 12)).foregroundStyle(Look.quiet).fixedSize(horizontal: false, vertical: true).padding(.leading, 6)
            }
        }
    }

    private func row(_ freeze: Freeze) -> some View {
        let game = chosen.games.first { $0.id == freeze.game }, shown = reading == freeze.id
        let newest = freezes.first { $0.game == freeze.game }?.id == freeze.id
        return VStack(alignment: .leading, spacing: 0) {
            HStack(spacing: 14) {
                Group { if let game { Cover(game: game, picture: chosen.library.picture(game), named: false) } else { Look.edge } }
                    .frame(width: 52, height: 39).clipShape(RoundedRectangle(cornerRadius: 9, style: .continuous)).accessibilityHidden(true)
                VStack(alignment: .leading, spacing: 2) {
                    Text(game?.title ?? freeze.game).font(Look.label(14)).lineLimit(1)
                    HStack(alignment: .firstTextBaseline, spacing: 5) {
                        Image(systemName: "hourglass").accessibilityHidden(true)
                        Text(freeze.words(newest && chosen.running.contains(freeze.game))).fixedSize(horizontal: false, vertical: true)
                    }
                    .font(.system(size: 12)).foregroundStyle(Look.quiet)
                }
                Spacer(minLength: 8)
                Text(freeze.date.formatted(.relative(presentation: .named))).font(.system(size: 12)).foregroundStyle(Look.quiet)
                Button { withAnimation(Motion.settle) { reading = shown ? nil : freeze.id } } label: { Image(systemName: "chevron.down").rotationEffect(.degrees(shown ? 180 : 0)) }
                    .buttonStyle(GlassButton(height: 32, round: true)).accessibilityLabel(shown ? "Hide the details" : "Show the details")
            }
            .padding(12)
            if shown { details(freeze.text) { copy("\(game?.title ?? freeze.game): \(freeze.text)") } }
        }
    }

    private func details(_ text: String, _ copy: @escaping () -> Void) -> some View {
        VStack(alignment: .leading, spacing: 12) {
            ScrollView { Text(text).font(.system(size: 12, design: .monospaced)).textSelection(.enabled).frame(maxWidth: .infinity, alignment: .leading) }.frame(maxHeight: 170).fixedSize(horizontal: false, vertical: true)
            Button(action: copy) { Label("Copy details", systemImage: "doc.on.doc") }.buttonStyle(GlassButton(height: 32))
        }
        .padding(.leading, 78).padding([.trailing, .bottom], 16).transition(.opacity)
    }

    private var nothing: some View {
        VStack(spacing: 12) {
            Porthole(size: 170, mood: .asleep)
            Text("All quiet").font(Look.title(24)).padding(.top, 10)
            Text("Games you add are made here, one after the other.").foregroundStyle(Look.quiet)
            Button("Add a game") { chosen.choose() }.buttonStyle(MainButton()).padding(.top, 8)
        }
        .frame(maxWidth: .infinity, maxHeight: .infinity).padding(.bottom, 60)
    }

    private func game(_ job: Job) -> Game? { chosen.games.first { $0.id == job.game } }

    private func current(_ job: Job) -> some View {
        let game = chosen.games.first { $0.id == maker.working } ?? game(job)
        return HStack(spacing: 22) {
            Porthole(size: 104, done: maker.done, mood: .busy)
            VStack(alignment: .leading, spacing: 5) {
                Text(game?.title ?? job.title).font(Look.title(24)).lineLimit(1)
                Text(maker.step).font(.system(size: 14)).contentTransition(.opacity)
                ProgressView(value: maker.done).tint(Look.cream).padding(.top, 6)
                TimelineView(.periodic(from: job.date, by: 1)) { at in
                    Text("\(Int(maker.done * 100))%, \(length(at.date.timeIntervalSince(job.date))) so far").font(.system(size: 12).monospacedDigit()).foregroundStyle(Look.quiet)
                }
            }
            .animation(Motion.settle, value: maker.done)
            Button("Stop") { works.stop(job) }.buttonStyle(GlassButton(height: 38))
        }
        .padding(20).panel(24)
        .contentShape(Rectangle()).onTapGesture { if let game { chosen.open(game) } }
    }

    @ViewBuilder private func section(_ title: String, _ jobs: [Job]) -> some View {
        if !jobs.isEmpty {
            VStack(alignment: .leading, spacing: 8) {
                Text(title).font(Look.label(13)).foregroundStyle(Look.quiet).padding(.leading, 6)
                VStack(spacing: 0) {
                    ForEach(jobs) { job in
                        row(job)
                        if job.id != jobs.last?.id { Rectangle().fill(Look.edge).frame(height: 1).padding(.leading, 78) }
                    }
                }
                .panel()
            }
        }
    }

    private func row(_ job: Job) -> some View {
        VStack(alignment: .leading, spacing: 0) {
            HStack(spacing: 14) {
                Group { if let game = game(job) { Cover(game: game, picture: chosen.library.picture(game), named: false) } else { ZStack { Look.edge; Image(systemName: "questionmark") } } }
                    .frame(width: 52, height: 39).clipShape(RoundedRectangle(cornerRadius: 9, style: .continuous))
                VStack(alignment: .leading, spacing: 2) {
                    Text(job.title).font(Look.label(14)).lineLimit(1).truncationMode(.middle)
                    HStack(spacing: 5) {
                        Image(systemName: symbol(job.state)).foregroundStyle(job.state == .failed ? Look.coral : job.state == .done ? .green : Look.quiet)
                        Text(words(job)).foregroundStyle(Look.quiet).lineLimit(1)
                    }
                    .font(.system(size: 12))
                }
                Spacer(minLength: 8)
                if job.over { Text(job.date.formatted(.relative(presentation: .named))).font(.system(size: 12)).foregroundStyle(Look.quiet) }
                if job.state == .waiting { Button("Remove") { works.stop(job) }.buttonStyle(GlassButton(height: 32)) }
                if job.mac == true { Button("Check my Mac") { chosen.go(.mac) }.buttonStyle(GlassButton(height: 32)) }
                if works.canRepeat(job) { Button(job.doubted == true ? "Try anyway" : "Try again") { works.again(job) }.buttonStyle(GlassButton(height: 32)) }
                if !job.detail.isEmpty {
                    Button { withAnimation(Motion.settle) { open = open == job.id ? nil : job.id } } label: { Image(systemName: "chevron.down").rotationEffect(.degrees(open == job.id ? 180 : 0)) }
                        .buttonStyle(GlassButton(height: 32, round: true)).accessibilityLabel(open == job.id ? "Hide the details" : "Show the details")
                }
                if job.state == .done, let game = game(job), chosen.library.apps[game.id] != nil { Button("Open") { chosen.open(game) }.buttonStyle(GlassButton(height: 32)) }
            }
            .padding(12)
            if open == job.id { details(job.detail) { copy(job) } }
        }
        .contentShape(Rectangle())
        .contextMenu {
            if job.over { Button("Remove from This List") { works.forget(job) } }
            if !job.detail.isEmpty { Button("Copy Details") { copy(job) } }
        }
    }

    private func copy(_ job: Job) { copy("\(job.title): \(job.text)\n\(job.detail)") }
    private func copy(_ text: String) {
        NSPasteboard.general.clearContents()
        NSPasteboard.general.setString(text, forType: .string)
        chosen.say("The details are on the clipboard")
    }
    private func symbol(_ state: Job.State) -> String { [.waiting: "hourglass", .done: "checkmark.circle.fill", .failed: "exclamationmark.triangle.fill", .stopped: "stop.circle.fill"][state] ?? "circle" }
    private func words(_ job: Job) -> String {
        switch job.state {
        case .waiting: "Waiting for its turn"
        case .making: maker.step
        case .done: "Made in \(length(job.seconds))"
        case .failed, .stopped: job.text
        }
    }
    private func length(_ seconds: Double) -> String { Duration.seconds(max(seconds.rounded(), 1)).formatted(.units(allowed: [.hours, .minutes, .seconds], width: .abbreviated)) }
}
