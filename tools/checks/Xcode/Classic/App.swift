import Kit
import SwiftUI

@main struct ClassicApp: App {
    var body: some Scene { WindowGroup { ContentView().onAppear { check() } } }
}
struct ContentView: View {
    var body: some View {
        VStack(spacing: 20) {
            Image(.logo).resizable().frame(width: 120, height: 120)
            Text("greeting").foregroundStyle(.brandBlue)
            Text(verbatim: "\(Counter().next()) \(Kit.name) \(OldThing().word())")
            Button("Accent") {}.buttonStyle(.borderedProminent)
        }
    }
}
@MainActor func check() {
    let i = Bundle.main.infoDictionary ?? [:]; var bad: [String] = []
    func expect(_ ok: Bool, _ what: String) { if !ok { bad.append(what) } }
    expect(OldThing().word() == "from Objective-C 7", "Objective-C: \(OldThing().word())")
    expect(Kit.name == "Kit", "the framework")
    expect(UIImage(resource: .logo).size.width == 40, "the picture")
    expect(UIColor(resource: .brandBlue).cgColor.components?.last == 1, "the colour")
    expect(i["CFBundleShortVersionString"] as? String == "3.4", "the version")
    expect(i["FromConfig"] as? String == "hello config", "the .xcconfig: \(i["FromConfig"] ?? "nothing")")
    expect(i["NSCameraUsageDescription"] as? String == "To test", "a key of the settings")
    expect(NSLocalizedString("greeting", comment: "") == "Good day", "the language")
    expect(Bundle.main.url(forResource: "Classic", withExtension: "appex", subdirectory: "PlugIns") == nil && Bundle.main.builtInPlugInsURL.map { (try? FileManager.default.contentsOfDirectory(atPath: $0.path))?.count == 1 } == true, "the widget")
#if SPECIAL
#else
    bad.append("the condition")
#endif
    print(bad.isEmpty ? "XCODE OK" : "XCODE BAD: " + bad.joined(separator: ", "))
}
