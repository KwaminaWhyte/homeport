import SwiftUI

/// In Homeport's settings, under "Making games". peel.py names "Memory for unpacking" when a tool was stopped for its memory: change both together.
struct WorkloadRows: View {
    @Binding var workload: Workload

    var body: some View {
        row("Memory for unpacking", "A tool that takes more while it opens a package is stopped. Raise it when a package that you trust needs more.",
            Workload.words(workload.memory), usual: workload.memory == workload.usualMemory) { workload.memory = workload.usualMemory } choices: {
            Picker("Memory for unpacking", selection: $workload.memory) {
                ForEach(workload.memories, id: \.self) { Text(Workload.words($0) + ($0 == workload.usualMemory ? " (usual)" : "")).tag($0) }
            }
        }
        Rectangle().fill(Look.edge).frame(height: 1)
        row("Processor cores for building", "More of them make a game sooner and leave less for other apps. No more work at once than fit in half of this Mac's memory.",
            "\(workload.jobs) of \(workload.cores)", usual: workload.jobs == workload.usualJobs) { workload.jobs = workload.usualJobs } choices: {
            Picker("Processor cores for building", selection: $workload.jobs) {
                ForEach(1...workload.cores, id: \.self) { Text(String($0) + ($0 == workload.usualJobs ? " (usual)" : "")).tag($0) }
            }
        }
        Text("Changes count from the next game that is made.").font(.system(size: 12)).foregroundStyle(Look.quiet)
    }

    private func row<Choices: View>(_ title: String, _ more: String, _ now: String, usual: Bool, reset: @escaping () -> Void, @ViewBuilder choices: () -> Choices) -> some View {
        HStack(alignment: .center, spacing: 12) {
            VStack(alignment: .leading, spacing: 2) {
                Text(title)
                Text(more).font(.system(size: 12)).foregroundStyle(Look.quiet).fixedSize(horizontal: false, vertical: true)
            }
            Spacer(minLength: 0)
            Menu(now) { choices().pickerStyle(.inline).labelsHidden() }.fixedSize().accessibilityLabel(title).accessibilityValue(now)
            Button("Reset", action: reset).buttonStyle(GlassButton(height: 32)).disabled(usual).help("Back to the usual").accessibilityLabel("Reset \(title.lowercased())")
        }
    }
}
