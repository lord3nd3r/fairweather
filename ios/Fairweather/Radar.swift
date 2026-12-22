import SwiftUI
import WebKit

// Serialize rendering and retain only a bounded set of compressed frames.
private actor Renderer {
    private let frames = NSCache<NSString, NSData>()
    private let volumes = NSCache<NSString, NSData>()

    init() {
        frames.totalCostLimit = 12 << 20
        volumes.totalCostLimit = 48 << 20
    }

    func png(key: String, options: Int32) async throws -> Data {
        let token = "\(key).\(options)" as NSString
        if let hit = frames.object(forKey: token) { return hit as Data }
        let volume: Data
        if let hit = volumes.object(forKey: key as NSString) {
            volume = hit as Data
        } else {
            let url = URL(string: "https://unidata-nexrad-level2.s3.amazonaws.com/" + key)!
            let (data, response) = try await URLSession.shared.data(from: url)
            guard (response as? HTTPURLResponse)?.statusCode == 200, data.count <= 32 << 20
            else { throw URLError(.badServerResponse) }
            volumes.setObject(data as NSData, forKey: key as NSString, cost: data.count)
            volume = data
        }
        try Task.checkCancellation()
        guard let image = FWImage(volume, String(key.split(separator: "/")[3]), options)
        else { throw URLError(.cannotDecodeContentData) }
        frames.setObject(image as NSData, forKey: token, cost: image.count)
        return image
    }
}

final class MapResources: NSObject, WKURLSchemeHandler, WKNavigationDelegate {
    private let renderer = Renderer()
    private var jobs = [ObjectIdentifier: Task<Void, Never>]()
    var refresh = 0

    func webView(_ webView: WKWebView, decidePolicyFor action: WKNavigationAction,
                 decisionHandler: @escaping (WKNavigationActionPolicy) -> Void) {
        decisionHandler(action.request.url?.scheme == "fwmap" ? .allow : .cancel)
    }

    func webView(_ webView: WKWebView, start task: WKURLSchemeTask) {
        let id = ObjectIdentifier(task)
        jobs[id] = Task { @MainActor in
            defer { jobs[id] = nil }
            do {
                guard let url = task.request.url, url.host == "app",
                      let components = URLComponents(url: url, resolvingAgainstBaseURL: false)
                else { throw URLError(.badURL) }
                func value(_ key: String) -> String {
                    components.queryItems?.first { $0.name == key }?.value ?? ""
                }
                let data: Data
                let mime: String
                if url.path == "/station", let lat = Double(value("lat")), let lon = Double(value("lon")) {
                    data = FWStation(lat, lon)
                    mime = "application/json"
                } else if url.path.hasPrefix("/volume/"), let bits = Int32(value("options")) {
                    let key = String(url.path.dropFirst(8))
                    guard key.range(of: #"^(\d{4})/(\d{2})/(\d{2})/([A-Z0-9]{4})/\4\1\2\3_\d{6}_V06$"#,
                                    options: .regularExpression) != nil else { throw URLError(.badURL) }
                    data = try await renderer.png(key: key, options: bits)
                    mime = "image/png"
                } else {
                    guard url.path.hasPrefix("/assets/"), !url.path.contains(".."),
                          let root = Bundle.main.resourceURL else { throw URLError(.badURL) }
                    data = try Data(contentsOf: root.appendingPathComponent(String(url.path.dropFirst())))
                    mime = ["html":"text/html", "js":"application/javascript", "css":"text/css",
                            "png":"image/png"][url.pathExtension] ?? "application/octet-stream"
                }
                guard !Task.isCancelled else { return }
                task.didReceive(HTTPURLResponse(url: url, statusCode: 200, httpVersion: nil,
                    headerFields: ["Content-Type":mime,"Access-Control-Allow-Origin":"*"])!)
                task.didReceive(data)
                task.didFinish()
            } catch {
                if !Task.isCancelled { task.didFailWithError(error) }
            }
        }
    }

    func webView(_ webView: WKWebView, stop task: WKURLSchemeTask) {
        jobs.removeValue(forKey: ObjectIdentifier(task))?.cancel()
    }
}

struct RadarView: UIViewRepresentable {
    let place: Place
    let refresh: Int
    @Environment(\.colorScheme) private var scheme

    func makeCoordinator() -> MapResources { MapResources() }

    func makeUIView(context: Context) -> WKWebView {
        let configuration = WKWebViewConfiguration()
        configuration.setURLSchemeHandler(context.coordinator, forURLScheme: "fwmap")
        let view = WKWebView(frame: .zero, configuration: configuration)
        view.navigationDelegate = context.coordinator
        view.scrollView.isScrollEnabled = false
        context.coordinator.refresh = refresh
        var url = URLComponents(string: "fwmap://app/assets/radar_map.html")!
        url.queryItems = [
            URLQueryItem(name: "lat", value: String(place.latitude)),
            URLQueryItem(name: "lon", value: String(place.longitude)),
            URLQueryItem(name: "cc", value: place.country_code),
            URLQueryItem(name: "dark", value: scheme == .dark ? "1" : "0")
        ]
        view.load(URLRequest(url: url.url!))
        return view
    }

    func updateUIView(_ view: WKWebView, context: Context) {
        view.evaluateJavaScript("window.fwSetTheme?.(\(scheme == .dark))")
        if refresh != context.coordinator.refresh {
            context.coordinator.refresh = refresh
            view.evaluateJavaScript("window.fwRefreshRadar?.()")
        }
    }
}
