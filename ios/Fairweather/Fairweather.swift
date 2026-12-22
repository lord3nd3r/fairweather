import SwiftUI

@main
struct Fairweather: App {
    var body: some Scene { WindowGroup { Home() } }
}

struct Home: View {
    @AppStorage("places") private var saved = Data()
    @AppStorage("metric") private var metric = false
    @State private var picking = false
    @State private var refresh = 0
    @State private var tab = 0
    @State private var weather: Weather?
    @State private var warnings: Warnings?
    @State private var alertError = false
    @State private var failure: String?
    private var places: [Place] {
        (try? JSONDecoder().decode([Place].self, from: saved)) ?? [.seattle]
    }
    private var place: Place { places.first ?? .seattle }

    var body: some View {
        NavigationStack {
            TabView(selection: $tab) {
                conditions.tabItem { Label("Weather", systemImage: "cloud.sun") }.tag(0)
                RadarView(place: place, refresh: refresh).id(place.id)
                    .tabItem { Label("Radar", systemImage: "scope") }.tag(1)
            }
            .navigationBarTitleDisplayMode(.inline)
            .toolbar {
                ToolbarItem(placement: .topBarLeading) {
                    Button { picking = true } label: {
                        Label(place.title, systemImage: "mappin.and.ellipse").labelStyle(.titleAndIcon).lineLimit(1)
                    }
                }
                ToolbarItemGroup(placement: .topBarTrailing) {
                    Button(metric ? "°C" : "°F") { metric.toggle() }
                    Button { refresh += 1 } label: { Image(systemName: "arrow.clockwise") }
                        .accessibilityLabel("Refresh")
                }
            }
        }
        .sheet(isPresented: $picking) {
            Places(saved: places) { selected in
                if selected.id != place.id { weather = nil; warnings = nil; failure = nil }
                let next = [selected] + places.filter { $0.id != selected.id }
                saved = (try? JSONEncoder().encode(Array(next.prefix(20)))) ?? saved
                picking = false
            }
        }
        .task(id: "\(place.id)/\(refresh)") { await load(place) }
    }

    @MainActor private func load(_ location: Place) async {
        failure = nil
        alertError = false
        do {
            let result = try await API.forecast(location)
            guard !Task.isCancelled else { return }
            weather = result
        } catch {
            if Task.isCancelled { return }
            failure = weather == nil ? "Forecast unavailable. Tap refresh to retry." : "Couldn’t refresh. Showing previous observations."
        }
        if location.country_code == "US" {
            do {
                let point = String(format: "%.4f,%.4f", locale: Locale(identifier:"en_US_POSIX"),
                                   location.latitude, location.longitude)
                let result: Warnings = try await API.get("https://api.weather.gov/alerts/active", ["point":point])
                if !Task.isCancelled { warnings = result }
            } catch {
                if !Task.isCancelled { warnings = nil; alertError = true }
            }
        }
    }

    private func temperature(_ c: Double?) -> String {
        guard let c else { return "—" }
        return "\(Int((metric ? c : c * 1.8 + 32).rounded()))°"
    }
    private func chance(_ n: Int?) -> String { n.map { "\($0)%" } ?? "—" }

    private var conditions: some View {
        List {
            if let failure { Text(failure).foregroundStyle(.orange) }
            if alertError { Text("US alerts unavailable").foregroundStyle(.orange) }
            ForEach(warnings?.features ?? []) { alert in
                DisclosureGroup {
                    Text([alert.properties.description, alert.properties.instruction].compactMap { $0 }.joined(separator: "\n"))
                } label: {
                    Label(alert.properties.event, systemImage:"exclamationmark.triangle.fill").foregroundStyle(.orange)
                }
            }
            if let w = weather {
                let c = w.current
                Section {
                    HStack {
                        Image(systemName:c.symbol).font(.largeTitle).symbolRenderingMode(.multicolor)
                        Text(temperature(c.temperature_2m)).font(.system(size:56,weight:.medium,design:.rounded))
                        Spacer()
                        Text("Feels like \(temperature(c.apparent_temperature))")
                    }
                    LabeledContent("Humidity", value:"\(c.relative_humidity_2m)%")
                    LabeledContent("Wind", value:"\(Int((c.wind_speed_10m * (metric ? 1 : 0.6214)).rounded())) " + (metric ? "km/h" : "mph"))
                    if let rise = w.daily.sunrise.first, let set = w.daily.sunset.first {
                        LabeledContent("Sunrise / sunset", value:"\(rise.suffix(5)) / \(set.suffix(5))")
                    }
                } header: { Text("Observed \(c.time.suffix(5)) \(w.timezone_abbreviation)") }
                Section("Next 24 hours") {
                    ScrollView(.horizontal) {
                        HStack(spacing:18) {
                            ForEach(Array(w.hourly.time.indices.filter {
                                w.hourly.time[$0].prefix(13) >= c.time.prefix(13)
                            }.prefix(24)), id:\.self) { i in
                                VStack(spacing:8) {
                                    Text(String(w.hourly.time[i].suffix(5))).font(.caption)
                                    Text(temperature(w.hourly.temperature_2m[i])).bold()
                                    Text(chance(w.hourly.precipitation_probability[i])).foregroundStyle(.blue)
                                }
                            }
                        }
                    }
                }
                Section("Seven days") {
                    ForEach(w.daily.time.indices, id:\.self) { i in
                        HStack {
                            Text(i == 0 ? "Today" : String(w.daily.time[i].suffix(5)))
                            Spacer()
                            Text(chance(w.daily.precipitation_probability_max[i])).foregroundStyle(.blue)
                            Text(temperature(w.daily.temperature_2m_min[i])).foregroundStyle(.secondary).frame(width:50)
                            Text(temperature(w.daily.temperature_2m_max[i])).bold().frame(width:50)
                        }
                    }
                }
                Text("Open-Meteo · US alerts from NWS").font(.footnote).foregroundStyle(.secondary)
            } else if failure == nil { ProgressView("Loading weather…") }
        }
        .refreshable { refresh += 1 }
    }
}

private struct Places: View {
    let saved: [Place]
    let choose: (Place) -> Void
    @Environment(\.dismiss) private var dismiss
    @StateObject private var gps = Locator()
    @State private var query = ""
    @State private var results: [Place] = []
    @State private var message = ""

    var body: some View {
        NavigationStack {
            List {
                Button { gps.locate() } label: { Label("Use current location", systemImage:"location") }
                if !gps.message.isEmpty { Text(gps.message) }
                if !message.isEmpty { Text(message) }
                Section(query.count < 2 ? "Saved" : "Results") {
                    ForEach(query.count < 2 ? saved : results) { city in
                        Button(city.title) { choose(city) }
                    }
                }
            }
            .navigationTitle("Locations")
            .searchable(text:$query,prompt:"City or postal code")
            .toolbar { Button("Close") { dismiss() } }
            .onChange(of:gps.place) { _, place in if let place { choose(place) } }
            .task(id:query) {
                results = []
                message = ""
                guard query.count >= 2 else { return }
                do {
                    try await Task.sleep(nanoseconds:300_000_000)
                    let response: Search = try await API.get("https://geocoding-api.open-meteo.com/v1/search",
                                                              ["name":query,"count":"10"])
                    try Task.checkCancellation()
                    results = response.results ?? []
                    if results.isEmpty { message = "No locations found." }
                } catch {
                    if !Task.isCancelled { message = "Search unavailable. Try again." }
                }
            }
        }
    }
}
