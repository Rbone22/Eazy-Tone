; Instalador de Eazy Tune para Windows (Inno Setup 6)
; Uso: iscc /DAppVersion=1.0.0 /DBuildDir=<ruta a EazyTune_artefacts\Release> [/DWithAAX] EazyTune.iss

#ifndef AppVersion
  #define AppVersion "1.0.0"
#endif
#ifndef BuildDir
  #define BuildDir "..\..\build\EazyTune_artefacts\Release"
#endif

[Setup]
AppId={{925A9AA1-AD46-4177-8953-6E0EF120D117}
AppName=Eazy Tune
AppVersion={#AppVersion}
AppVerName=Eazy Tune {#AppVersion}
AppPublisher=Eazy Audio
DefaultDirName={commonpf64}\Eazy Audio\Eazy Tune
DisableDirPage=yes
DisableProgramGroupPage=yes
DisableReadyPage=no
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
PrivilegesRequired=admin
WizardStyle=modern
Compression=lzma2
SolidCompression=yes
OutputDir=.
OutputBaseFilename=EazyTune-{#AppVersion}-Windows-Setup
UninstallDisplayName=Eazy Tune {#AppVersion}
CloseApplications=yes

[Languages]
Name: "spanish"; MessagesFile: "compiler:Languages\Spanish.isl"
Name: "english"; MessagesFile: "compiler:Default.isl"

[Types]
Name: "full"; Description: "Full"
Name: "custom"; Description: "Custom"; Flags: iscustom

[Components]
Name: "vst3"; Description: "VST3 (FL Studio, Cubase, Ableton, Studio One, Reaper...)"; Types: full custom
#ifdef WithAAX
Name: "aax"; Description: "AAX (Pro Tools)"; Types: full custom
#endif

[InstallDelete]
; Quita versiones anteriores antes de copiar la nueva
Type: filesandordirs; Name: "{commoncf64}\VST3\Eazy Tune.vst3"; Components: vst3
#ifdef WithAAX
Type: filesandordirs; Name: "{commoncf64}\Avid\Audio\Plug-Ins\Eazy Tune.aaxplugin"; Components: aax
#endif

[Files]
Source: "{#BuildDir}\VST3\Eazy Tune.vst3\*"; DestDir: "{commoncf64}\VST3\Eazy Tune.vst3"; Components: vst3; Flags: ignoreversion recursesubdirs createallsubdirs
#ifdef WithAAX
Source: "{#BuildDir}\AAX\Eazy Tune.aaxplugin\*"; DestDir: "{commoncf64}\Avid\Audio\Plug-Ins\Eazy Tune.aaxplugin"; Components: aax; Flags: ignoreversion recursesubdirs createallsubdirs
#endif
Source: "..\guide\pdf\EazyTune-Guia-de-instalacion-ES.pdf"; DestDir: "{app}"; Flags: ignoreversion
Source: "..\guide\pdf\EazyTune-Installation-Guide-EN.pdf"; DestDir: "{app}"; Flags: ignoreversion

[Icons]
Name: "{commonprograms}\Eazy Audio\Eazy Tune - Guia de instalacion"; Filename: "{app}\EazyTune-Guia-de-instalacion-ES.pdf"; Languages: spanish
Name: "{commonprograms}\Eazy Audio\Eazy Tune - Installation Guide"; Filename: "{app}\EazyTune-Installation-Guide-EN.pdf"; Languages: english

[Run]
Filename: "{app}\EazyTune-Guia-de-instalacion-ES.pdf"; Description: "Abrir la guia de instalacion (PDF)"; Flags: postinstall shellexec skipifsilent nowait; Languages: spanish
Filename: "{app}\EazyTune-Installation-Guide-EN.pdf"; Description: "Open the installation guide (PDF)"; Flags: postinstall shellexec skipifsilent nowait; Languages: english

[UninstallDelete]
Type: filesandordirs; Name: "{commoncf64}\VST3\Eazy Tune.vst3"
#ifdef WithAAX
Type: filesandordirs; Name: "{commoncf64}\Avid\Audio\Plug-Ins\Eazy Tune.aaxplugin"
#endif

[Messages]
spanish.FinishedLabel=Eazy Tune se ha instalado.%n%nAbre tu DAW y vuelve a buscar plugins (en FL Studio: Options > Manage plugins > Find plugins).
english.FinishedLabel=Eazy Tune has been installed.%n%nOpen your DAW and rescan your plugins (FL Studio: Options > Manage plugins > Find plugins).
