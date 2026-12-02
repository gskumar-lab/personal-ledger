Name:           ledger-app
Version:        0.4.2
Release:        1%{?dist}
Summary:        Track who owes you and who you owe, in the FinTUI ledger

License:        MIT
URL:            https://github.com/gskumar-lab/personal-ledger
Source0:        %{name}-%{version}.tar.gz

BuildRequires:  gcc-c++
BuildRequires:  make
BuildRequires:  qt6-qtbase-devel
BuildRequires:  qt6-qtdeclarative-devel

Requires:       qt6-qtbase
Requires:       qt6-qtdeclarative
Recommends:     git
Recommends:     xdg-desktop-portal

%description
A keyboard-driven desktop app for the FinTUI ledger (~/.fintui/data.json),
supporting pending/settled accounts, payments, reminders, WhatsApp drafts,
CSV export, and Git cloud sync.

%prep
%setup -q

%build
mkdir -p build
cd build
qmake6 ../ledger-app.pro PREFIX=%{_prefix}
%make_build

%install
rm -rf $RPM_BUILD_ROOT
install -Dm755 build/%{name} %{buildroot}%{_bindir}/%{name}
install -Dm644 pkgbuild/%{name}.desktop %{buildroot}%{_datadir}/applications/%{name}.desktop
install -Dm644 pkgbuild/%{name}.svg %{buildroot}%{_datadir}/icons/hicolor/scalable/apps/%{name}.svg

%files
%license LICENSE
%doc README.md
%{_bindir}/%{name}
%{_datadir}/applications/%{name}.desktop
%{_datadir}/icons/hicolor/scalable/apps/%{name}.svg

%changelog
* Wed Dec 02 2026 SanthoshKumar G <gskumar25792@gmail.com> - 0.4.2-1
- Fix Qt 6.2/6.4 money formatting using Number.toLocaleString(Qt.locale())
- Add PDF statement and detailed payments CSV exports
- Record initial account amount as the first payment in history
- Polish wordings and update Hindi translations

* Wed Dec 02 2026 SanthoshKumar G <gskumar25792@gmail.com> - 0.4.1-1
- Bump version to 0.4.1 for cross-distro release

* Wed Dec 02 2026 SanthoshKumar G <gskumar25792@gmail.com> - 0.4.0-1
- Add cross-distribution packaging and Qt 6.2/6.4 compatibility fixes
