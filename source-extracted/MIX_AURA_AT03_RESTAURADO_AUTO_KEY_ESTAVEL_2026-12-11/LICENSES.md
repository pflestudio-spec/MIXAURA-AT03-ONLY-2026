# Licencas e dependencias

- **JUCE 8.0.4** (baixado automaticamente pelo CMake/FetchContent na primeira compilacao).
  Licenca dupla: AGPLv3 ou licenca comercial JUCE (gratuita "Starter" abaixo do limite de receita
  definido pela Raw Material Software). Para distribuir o plugin comercialmente, verifique os termos em https://juce.com/legal
- **OpenSSL 3.x** (biblioteca `libcrypto`, vinculada estaticamente ao plugin para verificar
  assinaturas Ed25519). Licenca Apache 2.0; o pacote de instalacao inclui o arquivo de copyright
  fornecido pelo pacote vcpkg usado na compilacao.
- **VST3 SDK** (incluido no JUCE) - licenca MIT (Steinberg). "VST" e marca registrada da Steinberg.
- Algoritmos proprios do projeto: YIN (de Cheveigne & Kawahara, 2002), PSOLA, perfis de tonalidade
  Krumhansl-Schmuckler - implementacoes originais, sem codigo de terceiros.
