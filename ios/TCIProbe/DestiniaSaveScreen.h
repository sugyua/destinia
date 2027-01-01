#pragma once
// Tela de backup do save (build 64), no visual de atualizacao oficial da
// Gamevil (diretriz do Marcio, 01/01/2027): fonte pixelada desenhada em
// codigo (nada de fonte do sistema), caixa escura com moldura dourada,
// titulo dourado/laranja, texto branco/cinza e icones pixel na paleta
// original. Nada de UI moderna de celular nem botao flutuante: a tela
// mora na mesma fileira de botoes que ja existia (botao SAVE ao lado de
// DADOS/PERFIL/RELATORIO/AJUSTES) e pausa o jogo igual as outras telas
// nativas (presentNativeScreen/closeHandler da Fase 5).
//
// O que faz (nucleo em destinia_save_backup.h):
//   * backup agora: snapshot de todos os saves vivos (ultimos 5);
//   * exportar: arquivo .destinia-save compartilhavel (share sheet);
//   * importar: escolhe um arquivo, valida inteiro e so aplica com
//     confirmacao explicita nesta tela;
//   * restaurar um snapshot da lista, tambem com confirmacao.
// Antes de qualquer restauracao o save atual e guardado (snapshot
// antes-de-restaurar + rotacao da Fase 3). Depois de restaurar, o app
// fecha para o jogo carregar o save restaurado do zero — com o jogo
// aberto, o estado em memoria sobrescreveria o arquivo restaurado no
// proximo save automatico. A confirmacao diz isso antes.
#import <UIKit/UIKit.h>

#import "DestiniaScreens.h"

@interface DestiniaSaveScreen : UIViewController <DestiniaNativeScreen>
@end

// Snapshot automatico na abertura do app (no maximo um a cada 6 h,
// ultimos 5 guardados). Roda fora da thread principal e nunca bloqueia
// o jogo; falha so vai para o log. Chamado uma vez pelo AppDelegate.
void DestiniaSaveAutoSnapshotOnLaunch(void);
