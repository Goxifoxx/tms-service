# TMS Service's

Application Windows native (C++ / Win32 + GDI+) — panel de gestion avec écran de connexion et tableau de bord.

- **Connexion test :** `admin` / `azerty123`
- Dégradé rouge→noir, logo TMS, sélecteur de langue, dashboard (KPI, graphiques, commandes).

## Installer depuis le CMD (Windows)

Ouvre **CMD** (ou PowerShell) et colle **une** de ces commandes :

### Installateur (install complète + raccourci Bureau)
```cmd
powershell -c "irm https://github.com/Goxifoxx/tms-service/raw/main/TMS-Service-Setup.exe -OutFile $env:TEMP\tms-setup.exe; Start-Process $env:TEMP\tms-setup.exe"
```

### Version portable (lance directement, sans installer)
```cmd
powershell -c "irm https://github.com/Goxifoxx/tms-service/raw/main/TMS-Service.exe -OutFile $env:USERPROFILE\Desktop\TMS.exe; Start-Process $env:USERPROFILE\Desktop\TMS.exe"
```

> SmartScreen peut avertir (exe non signé) : *Informations complémentaires → Exécuter quand même*.

## Compiler soi-même (Linux, mingw-w64)
```bash
x86_64-w64-mingw32-windres res.rc -O coff -o res.o
x86_64-w64-mingw32-g++ -O2 -s -std=c++17 -finput-charset=UTF-8 app.cpp res.o -o "TMS Service's.exe" \
  -mwindows -lgdiplus -lmsimg32 -lgdi32 -luser32 -lole32 -luuid -lcomctl32
```

## Fichiers
| Fichier | Rôle |
|---|---|
| `app.cpp` | Code source C++ |
| `res.rc` / `app.ico` | Ressources (icône, logo embarqué) |
| `installer.nsi` | Script installateur NSIS |
| `TMS-Service-Setup.exe` | Installateur Windows |
| `TMS-Service.exe` | Exécutable portable |
