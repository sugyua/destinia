# Build 45 — staging do Update 4 (08/12/2026)

Base: Build 44 oficial. Meta invariável: 16 FPS / 62,5 ms. Build 43 é referência de estabilidade. Build 44 aguarda teste físico.

## Integração inicial
Importados os cinco arquivos do módulo de monstros e IA da branch ios/u4-monstros-ia. O loader oficial e o workflow permanecem intactos; nenhum hook novo é ativado. Não é um IPA nem uma release.

## Bloqueadores antes de ativar
- A implementação atual do hook usa mapCheckFree vazio, alterando teleportes e decisões de IA. Integrar colisão real (Update 5) ou manter caminhos dependentes no ARM original.
- Morte por skill tipo 9 não aplica XP, missão ou drop no convidado; integrar os efeitos completos do U3 antes de ativar procSkill.
- moveMonster ainda não tem hook; não substituir sem validar colisões e tabelas de animação.
- Instalação atual remenda entradas em sequência; se uma posterior falhar, as anteriores podem continuar alteradas. Validar todas as assinaturas antes de escrever e implementar rollback completo.
- Callbacks atuais ignoram retorno de erro. Não ativar antes de resolver falhas de leitura/escrita e consistência do estado, sem repetir o erro dos builds 40/41.
- Vetores test_vectors_u4.txt e modelo de referência não estão entre os arquivos adicionados na branch U4. Recuperar/gerar vetores auditáveis; teste embutido de RNG sozinho não comprova paridade.
- Validar assinatura/endereço Thumb, GOT, RNG e registros em Unicorn vivo com a biblioteca real; testar efeitos observáveis, não só retorno.
- Não ligar DESTINIA_NATIVE_MONSTERS ou DESTINIA_NATIVE_COMBAT nesta etapa.

## Gate de release
Comparar Build 44 com 43 no iPhone por 10 minutos (save copiado, críticos, XP, drops, áudio, reinício e telemetria). Depois validar U4 isoladamente, comparar comportamento original, rodar CI e teste físico. Não publicar Build 45 sem artefato confirmado e aprovação dos gates. Update 5 permanece separado.
