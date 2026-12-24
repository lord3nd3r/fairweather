Name:           fairweather
Version:        1.2.6
Release:        1%{?dist}
Summary:        Native desktop weather client with interactive radar map and storm trackers
License:        MIT
URL:            https://github.com/lord3nd3r/fairweather
Packager:       Kristopher Craig <lord3nd3r@gmail.com>

BuildRequires:  cmake >= 3.16
BuildRequires:  gcc-c++
BuildRequires:  bzip2-devel
BuildRequires:  ninja-build
BuildRequires:  qt6-qtbase-devel

%description
Fairweather is a native Qt 6 desktop weather application featuring current
conditions, up to 20 saved favorite locations viewable together, plain-language
multi-day forecasts, an interactive zoomable weather map with IEM NEXRAD
animated radar, GOES satellite tiles, and hurricane/tornado/ice storm trackers,
US NWS severe weather alerts with desktop notifications, sun and moon astronomy,
system tray temperature readout, and daily CSV weather observation logs.

%prep
# Built from local source tree via build-rpm.sh or source tarball

%build
cmake -S %{_sourcedir}/fairweather-%{version} -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX=%{_prefix}
cmake --build build

%install
DESTDIR=%{buildroot} cmake --install build
QT_QPA_PLATFORM=offscreen ./build/fairweather --export-icons %{buildroot}%{_datadir}/icons/hicolor
cp %{_sourcedir}/fairweather-%{version}/LICENSE ./LICENSE
cp %{_sourcedir}/fairweather-%{version}/README.md ./README.md

%files
%license LICENSE
%doc README.md
%{_bindir}/fairweather
%{_datadir}/applications/fairweather.desktop
%{_datadir}/icons/hicolor/*/apps/fairweather.png
%{_datadir}/icons/hicolor/scalable/apps/fairweather.svg
%{_datadir}/metainfo/io.github.fairweather.Fairweather.metainfo.xml

%changelog
* Wed Dec 23 2026 Kristopher Craig <lord3nd3r@gmail.com> - 1.2.6-1
- Fix text contrast in desktop menus and expanded dropdowns.

* Wed Dec 23 2026 Kristopher Craig <lord3nd3r@gmail.com> - 1.2.5-1
- Add automatic Local HD station selection, adaptive smoothing and Futurecast.

* Wed Dec 23 2026 Kristopher Craig <lord3nd3r@gmail.com> - 1.2.4-1
- Fix alternating table row colors in dark and light themes, and keep live radar tiles fresh.

* Mon Dec 21 2026 Kristopher Craig <lord3nd3r@gmail.com> - 1.2.3-1
- Fix the Android radar basemap and overlays, and improve weather reliability on Android and desktop.

* Mon Dec 21 2026 Kristopher Craig <lord3nd3r@gmail.com> - 1.2.2-1
- Fix the Android app radar map area staying blank while the timeline played.

* Mon Dec 21 2026 Kristopher Craig <lord3nd3r@gmail.com> - 1.2.1-1
- Fix the Android app radar map (release JS bridge, bundled Leaflet, NEXRAD radar for US locations).

* Mon Dec 21 2026 Kristopher Craig <lord3nd3r@gmail.com> - 1.2.0-1
- Add the native Android app, published as a directly installable APK on GitHub Releases.

* Sun Dec 20 2026 Kristopher Craig <lord3nd3r@gmail.com> - 1.1.1-1
- Fix NOAA SWPC Kp index parsing on the Space tab for the updated planetary K-index JSON format.

* Sun Dec 20 2026 Kristopher Craig <lord3nd3r@gmail.com> - 1.1.0-1
- Add Extras tab (air quality, marine), Space tab (Mars weather, expanded Moon, geomagnetic activity), map overlays (infrared clouds, precipitation, snow cover, aurora oval, hazards, alert areas), and Canada/Germany alerts and radar.

* Sun Dec 20 2026 Kristopher Craig <lord3nd3r@gmail.com> - 1.0.1-1
- Add optional Abuse Me snarky forecast commentary mode, and updated README screenshots with generic demo locations.

* Sun Dec 20 2026 Kristopher Craig <lord3nd3r@gmail.com> - 1.0.0-1
- 1.0.0 release: Help menu and About dialog with release update check, version shown in the app, release signing and attestations, and all security fixes.

* Sun Dec 20 2026 Kristopher Craig <lord3nd3r@gmail.com> - 0.2.2-1
- Security hardening: input/URL validation, network response size limits, owner-only file permissions, CSV formula escaping, and updated Ubuntu runtime security packages.

* Sun Dec 20 2026 Kristopher Craig <lord3nd3r@gmail.com> - 0.2.1-1
- Add Docker image release.

* Sun Dec 20 2026 Kristopher Craig <lord3nd3r@gmail.com> - 0.2.0-1
- Cross-platform release with interactive radar map, storm trackers, and desktop icons.
