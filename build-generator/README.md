# Gerador de Build LAN

Interface web local para validar a toolchain e gerar uma nova build do modo LAN
sem executar comandos ADB. Abra `GERAR-BUILD-LAN.bat`; o backend Python inicia
em `http://127.0.0.1:8768/` e abre a interface no navegador.

## Modos

- **Atualização completa:** parte exclusivamente do APK original com SHA-256
  homologado e recompila a bridge Java e o hook ARM64 atuais.
- **Incremental nativo:** usa um APK já existente em `dist/` e substitui somente
  `libsf2lanhook.so`.
- **Incremental Java + ARM64:** usa somente bases cujas hashes já estão
  autorizadas pelo `repack-lan-native.ps1`.

## Segurança

- servidor HTTP restrito a loopback;
- saída determinística dentro de `dist/` e nunca sobrescrita;
- workspace único dentro de `build/build-generator/`;
- base e dependências verificadas antes de iniciar;
- parâmetros PowerShell montados por allowlist, sem aceitar caminhos livres;
- geração exige confirmação explícita;
- nenhuma rota executa ADB ou instala APKs.

## Testes

```powershell
cd build-generator
python -m unittest discover -s tests -v
```
