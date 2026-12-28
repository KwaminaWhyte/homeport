import SwiftUI

/// What is being made, what waits, and how the others went.
struct ActivityView: View {
    @ObservedObject var chosen: Chosen
    @ObservedObject var works: Works
    @ObservedObject var maker: Maker
    @ObservedObject var diary: Diary
    @State private var open: UUID?

    var body: some View {
        let now = diary.jobs.first { $0.state == .making }, waiting = works.waiting, over = diary.jobs.filter(\.over)
        VStack(spacing: 0) {
            Heading(title: "Activity", words: now == nil ? "Nothing is being made right now" : waiting.isEmpty ? "Making one game" : "Making one game, \(waiting.count) waiting") {
                if !over.isEmpty { Button("Clear finished") { withAnimation(Motion.settle) { works.clear() } }.buttonStyle(GlassButton(height: 38)) }
            }
            if diary.jobs.isEmpty { nothing } else {
                ScrollView {
                    VStack(alignment: .leading, spacing: 24) {
                        if let now { current(now).transition(.opacity) }
                        section("Next", waiting)
                        section("Before", over)
                    }
                    .padding(.horizontal, 28).padding(.top, 14).padding(.bottom, 34)
                    .animation(Motion.settle, value: diary.jobs)
                }
                .fading()
            }
        }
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
                if works.canRepeat(job) { Button("Try again") { works.again(job) }.buttonStyle(GlassButton(height: 32)) }
                if !job.detail.isEmpty {
                    Button { withAnimation(Motion.settle) { open = open == job.id ? nil : job.id } } label: { Image(systemName: "chevron.down").rotationEffect(.degrees(open == job.id ? 180 : 0)) }
                        .buttonStyle(GlassButton(height: 32, round: true)).accessibilityLabel(open == job.id ? "Hide the details" : "Show the details")
                }
                if job.state == .done, let game = game(job), chosen.library.apps[game.id] != nil { Button("Open") { chosen.open(game) }.buttonStyle(GlassButton(height: 32)) }
            }
            .padding(12)
            if open == job.id {
                VStack(alignment: .leading, spacing: 12) {
                    ScrollView { Text(job.detail).font(.system(size: 12, design: .monospaced)).textSelection(.enabled).frame(maxWidth: .infinity, alignment: .leading) }.frame(maxHeight: 170).fixedSize(horizontal: false, vertical: true)
                    Button { copy(job) } label: { Label("Copy details", systemImage: "doc.on.doc") }.buttonStyle(GlassButton(height: 32))
                }
                .padding(.leading, 78).padding([.trailing, .bottom], 16).transition(.opacity)
            }
        }
        .contentShape(Rectangle())
        .contextMenu {
            if job.over { Button("Remove from This List") { works.forget(job) } }
            if !job.detail.isEmpty { Button("Copy Details") { copy(job) } }
        }
    }

    private func copy(_ job: Job) {
        NSPasteboard.general.clearContents()
        NSPasteboard.general.setString("\(job.title): \(job.text)\n\(job.detail)", forType: .string)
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
