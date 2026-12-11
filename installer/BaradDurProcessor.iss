; Inno Setup script: Windows installer for Alien Processor
[Setup]
AppName=Alien Processor
AppVersion=2.0.0
AppPublisher=Alien Audio
DefaultDirName={autopf}\Alien Processor
DisableProgramGroupPage=yes
DisableDirPage=yes
OutputDir=..
OutputBaseFilename=AlienProcessor-Windows-Setup
ArchitecturesAllowed=x64
ArchitecturesInstallIn64BitMode=x64
PrivilegesRequired=admin
Compression=lzma
SolidCompression=yes

[Files]
Source: "..\dist\Alien Processor.vst3\*"; DestDir: "{commoncf64}\VST3\Alien Processor.vst3"; Flags: ignoreversion recursesubdirs createallsubdirs
