; Inno Setup script: Windows installer for Barad-Dur Processor
[Setup]
AppName=Barad-Dur Processor
AppVersion=2.0.0
AppPublisher=BaradDur Audio
DefaultDirName={autopf}\Barad-Dur Processor
DisableProgramGroupPage=yes
DisableDirPage=yes
OutputDir=..
OutputBaseFilename=BaradDurProcessor-Windows-Setup
ArchitecturesAllowed=x64
ArchitecturesInstallIn64BitMode=x64
PrivilegesRequired=admin
Compression=lzma
SolidCompression=yes

[Files]
Source: "..\dist\Barad-Dur Processor.vst3\*"; DestDir: "{commoncf64}\VST3\Barad-Dur Processor.vst3"; Flags: ignoreversion recursesubdirs createallsubdirs
Source: "..\dist\Barad-Dur Processor.exe"; DestDir: "{app}"; Flags: ignoreversion

[Icons]
Name: "{autoprograms}\Barad-Dur Processor"; Filename: "{app}\Barad-Dur Processor.exe"
