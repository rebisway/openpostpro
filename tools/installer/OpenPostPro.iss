; OpenPostPro - www.rebisway.com - contact@rebisway.com
; Copyright (C) 2024-2026 Thomas Gourgnier
; SPDX-License-Identifier: AGPL-3.0-or-later
;
; Windows installer (Inno Setup 6). Per user: no administrator rights, installed under %LocalAppData%\Programs\OpenPostPro.
; Built by tools\build-release.ps1 from the staged folder of the release (the same files as the zip):
;   ISCC /DVersion=1.3.1 /DStageDir=... /DOutputDir=... /DRepoDir=... OpenPostPro.iss

#ifndef Version
  #error Version, StageDir, OutputDir and RepoDir are given by tools\build-release.ps1
#endif

[Setup]
AppId={{3E8B7A64-2C1F-4D95-A0B8-7F5E94C2D6A1}
AppName=OpenPostPro
AppVersion={#Version}
AppVerName=OpenPostPro {#Version}
AppPublisher=Thomas Gourgnier
AppPublisherURL=https://openpostpro.rebisway.com
AppSupportURL=https://github.com/rebisway/openpostpro
VersionInfoVersion={#Version}
PrivilegesRequired=lowest
DefaultDirName={localappdata}\Programs\OpenPostPro
DisableProgramGroupPage=yes
LicenseFile={#RepoDir}\LICENSE
SetupIconFile={#RepoDir}\openpostpro\textures\openpostpro.ico
UninstallDisplayIcon={app}\openpostpro.exe
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
MinVersion=10.0
ChangesAssociations=yes
CloseApplications=yes
Compression=lzma2/max
SolidCompression=yes
WizardStyle=modern
OutputDir={#OutputDir}
OutputBaseFilename=OpenPostPro-v{#Version}-win64-setup

[Languages]
Name: "en"; MessagesFile: "compiler:Default.isl"
Name: "fr"; MessagesFile: "compiler:Languages\French.isl"
Name: "de"; MessagesFile: "compiler:Languages\German.isl"
Name: "es"; MessagesFile: "compiler:Languages\Spanish.isl"
Name: "it"; MessagesFile: "compiler:Languages\Italian.isl"
Name: "nl"; MessagesFile: "compiler:Languages\Dutch.isl"
Name: "pt"; MessagesFile: "compiler:Languages\BrazilianPortuguese.isl"

[CustomMessages]
en.Associate=Open the .opp files with OpenPostPro
fr.Associate=Ouvrir les fichiers .opp avec OpenPostPro
de.Associate=.opp-Dateien mit OpenPostPro öffnen
es.Associate=Abrir los archivos .opp con OpenPostPro
it.Associate=Apri i file .opp con OpenPostPro
nl.Associate=.opp-bestanden met OpenPostPro openen
pt.Associate=Abrir os arquivos .opp com o OpenPostPro
en.NoPython=Python 3.12 or later was not found (python3.dll in the PATH). OpenPostPro needs it to start: install it from python.org with "Add Python to PATH" checked.
fr.NoPython=Python 3.12 ou plus récent n'a pas été trouvé (python3.dll dans le PATH). OpenPostPro en a besoin pour démarrer : installez-le depuis python.org en cochant « Add Python to PATH ».
de.NoPython=Python 3.12 or later was not found (python3.dll in the PATH). OpenPostPro needs it to start: install it from python.org with "Add Python to PATH" checked.
es.NoPython=Python 3.12 or later was not found (python3.dll in the PATH). OpenPostPro needs it to start: install it from python.org with "Add Python to PATH" checked.
it.NoPython=Python 3.12 or later was not found (python3.dll in the PATH). OpenPostPro needs it to start: install it from python.org with "Add Python to PATH" checked.
nl.NoPython=Python 3.12 or later was not found (python3.dll in the PATH). OpenPostPro needs it to start: install it from python.org with "Add Python to PATH" checked.
pt.NoPython=Python 3.12 or later was not found (python3.dll in the PATH). OpenPostPro needs it to start: install it from python.org with "Add Python to PATH" checked.

[Tasks]
Name: "associate"; Description: "{cm:Associate}"
Name: "desktopicon"; Description: "{cm:CreateDesktopIcon}"; Flags: unchecked

[Files]
Source: "{#StageDir}\*"; DestDir: "{app}"; Flags: ignoreversion recursesubdirs createallsubdirs

[Icons]
Name: "{autoprograms}\OpenPostPro"; Filename: "{app}\openpostpro.exe"; WorkingDir: "{app}"
Name: "{autodesktop}\OpenPostPro"; Filename: "{app}\openpostpro.exe"; WorkingDir: "{app}"; Tasks: desktopicon

[Registry]
; the .opp files open with OpenPostPro (double click); the settings of the user stay in his own folder and are kept
Root: HKCU; Subkey: "Software\Classes\.opp"; ValueType: string; ValueName: ""; ValueData: "OpenPostPro.Drawing"; Flags: uninsdeletevalue; Tasks: associate
Root: HKCU; Subkey: "Software\Classes\OpenPostPro.Drawing"; ValueType: string; ValueName: ""; ValueData: "OpenPostPro drawing"; Flags: uninsdeletekey; Tasks: associate
Root: HKCU; Subkey: "Software\Classes\OpenPostPro.Drawing\DefaultIcon"; ValueType: string; ValueName: ""; ValueData: "{app}\openpostpro.exe,0"; Tasks: associate
Root: HKCU; Subkey: "Software\Classes\OpenPostPro.Drawing\shell\open\command"; ValueType: string; ValueName: ""; ValueData: """{app}\openpostpro.exe"" ""%1"""; Tasks: associate

[Run]
Filename: "{app}\openpostpro.exe"; Description: "{cm:LaunchProgram,OpenPostPro}"; WorkingDir: "{app}"; Flags: nowait postinstall skipifsilent

[Code]
// The versions installed by the former MSI package are removed first: they used the same folder, and removing one of them
// afterwards would delete the files of this installation
function PrepareToInstall(var NeedsRestart: Boolean): String;
var
  Installer, Products: Variant;
  Codes: TArrayOfString;
  I, Count, ResultCode: Integer;
begin
  Result := '';
  try
    Installer := CreateOleObject('WindowsInstaller.Installer');
    Products := Installer.RelatedProducts('{6B3F0C52-8D7A-4E1B-9C64-2A5E7D10F3B8}');
    Count := Products.Count;
    SetArrayLength(Codes, Count);
    for I := 0 to Count - 1 do
      Codes[I] := Products.Item(I);
  except
    Count := 0;
  end;
  for I := 0 to Count - 1 do
    if not Exec(ExpandConstant('{sys}\msiexec.exe'), '/x ' + Codes[I] + ' /passive /norestart', '', SW_SHOW, ewWaitUntilTerminated, ResultCode)
       or ((ResultCode <> 0) and (ResultCode <> 3010) and (ResultCode <> 1605)) then
      Result := 'The former installation of OpenPostPro could not be removed (code ' + IntToStr(ResultCode) + '). Remove it from the Windows settings, then run this installer again.';
end;

procedure CurStepChanged(CurStep: TSetupStep);
begin
  if (CurStep = ssPostInstall) and (FileSearch('python3.dll', GetEnv('PATH')) = '') then
    SuppressibleMsgBox(CustomMessage('NoPython'), mbInformation, MB_OK, IDOK);
end;
