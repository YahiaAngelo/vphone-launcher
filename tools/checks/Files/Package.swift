// swift-tools-version: 6.0
import PackageDescription

let package = Package(
    name: "Files",
    platforms: [.iOS(.v17)],
    products: [.library(name: "Files", targets: ["Files"]), .library(name: "OldStatic", type: .static, targets: ["Old"])],
    targets: [
        .target(name: "Files", dependencies: ["Old"]),
        .target(name: "Old", resources: [.copy("Data/word.txt")]),          // Objective-C with a resource, and a static library: both went wrong on Windows
    ]
)
