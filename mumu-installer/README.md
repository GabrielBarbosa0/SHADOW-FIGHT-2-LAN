# Instalador MuMu

Interface web local para selecionar uma build APK da pasta `dist/` e instalá-la
sequencialmente nas duas instâncias autorizadas do MuMu:

- `emulator-5554` (MuMu 1);
- `emulator-5556` (MuMu 2).

Abra `INSTALAR-BUILD-MUMU.bat`. O backend Python inicia em
`http://127.0.0.1:8767/` e abre a interface no navegador.

## Segurança

- o servidor HTTP aceita somente loopback;
- a instalação exige confirmação explícita;
- apenas APKs encontrados em `dist/` podem ser selecionados;
- nenhum dispositivo fora dos dois seriais MuMu é usado;
- `adb install -r -d` atualiza o pacote sem desinstalar ou apagar os dados;
- versão e data da atualização são verificadas com `dumpsys package`.

## Testes

```powershell
cd mumu-installer
python -m unittest discover -s tests -v
```
