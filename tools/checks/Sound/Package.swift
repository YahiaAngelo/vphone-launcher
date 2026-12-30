// swift-tools-version: 6.0
import PackageDescription

let package = Package(name: "Sound", platforms: [.iOS(.v17)], products: [.library(name: "Sound", targets: ["Sound"])], targets: [.target(name: "Sound")])
