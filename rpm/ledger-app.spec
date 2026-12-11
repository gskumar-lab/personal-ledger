Name:           ledger-app
Version:        0.5.1
Release:        1%{?dist}
Summary:        Keyboard-driven desktop Khata and personal ledger app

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
A keyboard-driven desktop Khata and personal ledger app supporting You Gave /
You Got entries, passbook running balances, reminders, WhatsApp drafts,
CSV/PDF statements, and Git cloud sync.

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
* Fri Dec 11 2026 Santhoshkumar G <gskumar25792@gmail.com> - 0.5.1-1
- Make Contacts view a balanced 50-50 split and add chronological Daybook view
- Make HeaderBar and DaybookView filter bar responsive for narrow windows and scaled text
- Fix stale Daybook tagFilter state, list selection bounds clamping, and narrow-layout Details button click handling

* Fri Dec 11 2026 Santhoshkumar G <gskumar25792@gmail.com> - 0.5.0-1
- Redesign data schema v2 with minor-unit integer math, UUIDs, phone, tags, and You Gave / You Got entries
- Add passbook running balances, single-contact PDF statements, Settings dialog, and tag/overdue filtering
- Add smart 3-way JSON merge for Git sync, async remote adoption, and expanded CLI commands
- Support light/dark Omarchy themes, responsive narrow layout, and editable/copyable WhatsApp messages

* Thu Dec 10 2026 Santhoshkumar G <gskumar25792@gmail.com> - 0.4.6-1
- Update README for v0.4.5 features and remove legacy FinTUI script references

* Thu Dec 10 2026 Santhoshkumar G <gskumar25792@gmail.com> - 0.4.5-1
- Default payment direction from account balance and fix negative balance formatting
- Unify header TO GIVE wording and scope WhatsApp reminders to receivables
- Add Reminders button with live due count to the header
- Clamp dialog heights to screen bounds and null-guard Overlay.overlay

* Thu Dec 10 2026 Santhoshkumar G <gskumar25792@gmail.com> - 0.4.4-1
- Split Pending queue into To receive and To give tabs and shortcuts
- Clamp floating window dimensions to available screen space and make toolbar flex

* Thu Dec 10 2026 Santhoshkumar G <gskumar25792@gmail.com> - 0.4.3-1
- Default queue to All and persist selected sort order
- Update detail labels to Initial and Received/Paid, and Net Paid in PDF export
- Remove translation machinery and keep English only
- Add To receive / To give selector to the Add/Edit account dialog
- Move detail action buttons before History and add bottom padding
- Add Export button before Sync in the header

* Wed Dec 02 2026 SanthoshKumar G <gskumar25792@gmail.com> - 0.4.2-1
- Fix Qt 6.2/6.4 money formatting using Number.toLocaleString(Qt.locale())
- Add PDF statement and detailed payments CSV exports
- Record initial account amount as the first payment in history
- Polish wordings and update Hindi translations

* Wed Dec 02 2026 SanthoshKumar G <gskumar25792@gmail.com> - 0.4.1-1
- Bump version to 0.4.1 for cross-distro release

* Wed Dec 02 2026 SanthoshKumar G <gskumar25792@gmail.com> - 0.4.0-1
- Add cross-distribution packaging and Qt 6.2/6.4 compatibility fixes
