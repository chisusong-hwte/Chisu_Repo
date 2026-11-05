// swift-tools-version: 5.9
import PackageDescription

let package = Package(
    name: "BoxControlLibrary",
    platforms: [
        .macOS("12.3")
    ],
    products: [
        .library(
            name: "BoxControlLibrary",
            type: .dynamic,
            targets: ["BoxControlLibrary"]
        )
    ],
    targets: [
        .target(
            name: "BoxControlLibrary",
            publicHeadersPath: "include"
        )
    ]
)
