import Combine
import Foundation
import CoreLocation

struct Place: Codable, Identifiable, Hashable {
    let name: String
    var admin1: String? = nil
    var country_code: String? = nil
    let latitude, longitude: Double
    var id: String { "\(latitude)/\(longitude)" }
    var title: String { [name, admin1 ?? country_code].compactMap { $0 }.joined(separator: ", ") }
    static let seattle = Place(name: "Seattle", admin1: "Washington", country_code: "US",
                               latitude: 47.6062, longitude: -122.3321)
}

struct Search: Decodable { let results: [Place]? }
struct Weather: Decodable {
    struct Current: Decodable {
        let temperature_2m, apparent_temperature, wind_speed_10m: Double
        let time: String
        let relative_humidity_2m, weather_code: Int
        var symbol: String {
            switch weather_code {
            case 0: return "sun.max.fill"
            case 1, 2: return "cloud.sun.fill"
            case 3: return "cloud.fill"
            case 45, 48: return "cloud.fog.fill"
            case 71...77, 85, 86: return "cloud.snow.fill"
            case 95...99: return "cloud.bolt.rain.fill"
            default: return "cloud.rain.fill"
            }
        }
    }
    struct Hourly: Decodable {
        let time: [String]
        let temperature_2m: [Double?]
        let precipitation_probability: [Int?]
    }
    struct Daily: Decodable {
        let time, sunrise, sunset: [String]
        let temperature_2m_min, temperature_2m_max: [Double?]
        let precipitation_probability_max: [Int?]
    }
    let current: Current
    let hourly: Hourly
    let daily: Daily
    let timezone_abbreviation: String
}

struct Warnings: Decodable {
    struct Alert: Decodable, Identifiable {
        struct Details: Decodable { let event: String; let description, instruction: String? }
        let id: String
        let properties: Details
    }
    let features: [Alert]
}

enum API {
    static func get<T: Decodable>(_ address: String, _ params: [String: String]) async throws -> T {
        var components = URLComponents(string: address)!
        components.queryItems = params.map { URLQueryItem(name: $0.key, value: $0.value) }
        var request = URLRequest(url: components.url!, timeoutInterval: 20)
        request.setValue("Fairweather-iOS/1.2.5 (https://github.com/lord3nd3r/fairweather)", forHTTPHeaderField: "User-Agent")
        let (data, response) = try await URLSession.shared.data(for: request)
        guard (response as? HTTPURLResponse)?.statusCode == 200 else { throw URLError(.badServerResponse) }
        return try JSONDecoder().decode(T.self, from: data)
    }

    static func forecast(_ place: Place) async throws -> Weather {
        let result: Weather = try await get("https://api.open-meteo.com/v1/forecast", [
            "latitude":String(place.latitude), "longitude":String(place.longitude), "timezone":"auto",
            "current":"temperature_2m,apparent_temperature,weather_code,relative_humidity_2m,wind_speed_10m",
            "hourly":"temperature_2m,precipitation_probability",
            "daily":"temperature_2m_max,temperature_2m_min,precipitation_probability_max,sunrise,sunset"
        ])
        let h = result.hourly, d = result.daily
        guard h.time.count == h.temperature_2m.count,
              h.time.count == h.precipitation_probability.count,
              d.time.count == d.temperature_2m_min.count,
              d.time.count == d.temperature_2m_max.count,
              d.time.count == d.precipitation_probability_max.count
        else { throw URLError(.cannotParseResponse) }
        return result
    }
}

final class Locator: NSObject, ObservableObject, CLLocationManagerDelegate {
    private let manager = CLLocationManager()
    @Published var place: Place?
    @Published var message = ""
    private var pending = false

    override init() {
        super.init()
        manager.delegate = self
        manager.desiredAccuracy = kCLLocationAccuracyKilometer
    }

    func locate() {
        pending = true
        message = "Finding your location…"
        locationManagerDidChangeAuthorization(manager)
    }

    func locationManagerDidChangeAuthorization(_ manager: CLLocationManager) {
        guard pending else { return }
        switch manager.authorizationStatus {
        case .notDetermined: manager.requestWhenInUseAuthorization()
        case .authorizedWhenInUse, .authorizedAlways: manager.requestLocation()
        default: pending = false; message = "Location access is off. Search for a city instead."
        }
    }

    func locationManager(_ manager: CLLocationManager, didFailWithError error: Error) {
        pending = false
        message = error.localizedDescription
    }

    func locationManager(_ manager: CLLocationManager, didUpdateLocations locations: [CLLocation]) {
        guard let location = locations.last else { return }
        pending = false
        Task { @MainActor in
            let address = try? await CLGeocoder().reverseGeocodeLocation(location).first
            self.place = Place(name: address?.locality ?? "Current location", admin1: address?.administrativeArea,
                               country_code: address?.isoCountryCode, latitude: location.coordinate.latitude,
                               longitude: location.coordinate.longitude)
            self.message = ""
        }
    }
}
