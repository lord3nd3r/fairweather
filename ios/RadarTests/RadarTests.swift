import XCTest
import WebKit
@testable import Fairweather

final class RadarTests: XCTestCase {
    @MainActor
    func testAutomaticStationSelection() async throws {
        let config = WKWebViewConfiguration()
        let handler = MapResources()
        config.setURLSchemeHandler(handler, forURLScheme: "fwmap")
        // Load the bundled map and real native station handler. Hold external
        // manifests so the test never needs live radar downloads.
        config.userContentController.addUserScript(WKUserScript(source: """
            const nativeFetch=window.fetch.bind(window);
            window.fetch=(url,opts)=>String(url).startsWith('/station?') ?
                nativeFetch(url,opts) : new Promise(()=>{});
            """, injectionTime: .atDocumentStart, forMainFrameOnly: true))
        let view = WKWebView(frame: CGRect(x: 0, y: 0, width: 390, height: 700), configuration: config)
        view.navigationDelegate = handler
        view.load(URLRequest(url: URL(string: "fwmap://app/assets/radar_map.html?lat=30.25&lon=-85.65&cc=US")!))

        func waitFor(_ expression: String) async throws {
            for _ in 0..<100 {
                if (try? await view.evaluateJavaScript(expression)) as? Bool == true { return }
                try await Task.sleep(nanoseconds: 100_000_000)
            }
            XCTFail("Map did not reach \(expression)")
        }
        try await waitFor("typeof window.fwSetLocation === 'function'")
        for (lon, zoom, expected) in [(-85.65,9,"KEVX"),(-84.35,10,"KTLH"),(-84.35,7,"")] {
            _ = try await view.evaluateJavaScript("map.setView([30.25,\(lon)],\(zoom),{animate:false});true")
            try await waitFor("(autoSite?.[0] || '') === '\(expected)'")
        }
    }
}
