@Echo off
REM Da WinCupl mit dem Pfad nicht klarkommt, wird der aktuelle Pfad zu X: substituiert
REM Alles läuft ab jetzt unter Laufwerk X:

REM Laufwerk X: anlegen und auf X wechseln
C:\Windows\System32\subst.exe X: "c:\Users\juerg\Documents\_Workspaces\Z80_by_JEG\CPLD_Test\Testsoftware\"
X:

Echo Laufwerk X: ist angelegt.
"%SystemRoot%\System32\timeout.exe" /t 3
