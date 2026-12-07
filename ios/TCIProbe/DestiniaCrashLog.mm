// Casca iOS do log de crash (Objective-C++). So compila no CI/macOS:
// usa UIKit, NSHomeDirectory e NSSetUncaughtExceptionHandler.
// Este arquivo NAO compila neste Linux — de proposito. O nucleo portatil
// (DestiniaCrashLog.cpp) e o que e testado aqui; este arquivo so e
// verificado por leitura + pelo build 43 no CI.
//
// A tela (DestiniaCrashScreen) e subclasse da base da Fase 5, mas com
// layout PROPRIO: os ajudantes da base (setupScreenWithTitle, addButton,
// addLabel) vivem numa extensao PRIVADA em DestiniaScreens.mm e nao podem
// ser chamados daqui. O visual copia o padrao da Fase 5 (fundo preto,
// rolagem, botoes 44 pt, texto branco) sem depender de API privada.
#import "DestiniaCrashLog.h"
#import <UIKit/UIKit.h>
#include <cstring>
#include <string>

namespace {
// "2026-12-07T17:32:10-03:00" -> "07/12/2026 17:32" (tela). Se nao der
// para converter, devolve o texto original.
NSString *DestiniaCrashDisplayDate(const char *iso) {
    if (!iso || std::strlen(iso) < 16) return iso ? [NSString stringWithUTF8String:iso] : @"data desconhecida";
    std::string s(iso, 16); // "2026-12-07T17:32"
    return [NSString stringWithFormat:@"%c%c/%c%c/%c%c%c%c %c%c:%c%c",
        s[8], s[9], s[5], s[6], s[0], s[1], s[2], s[3],
        s[11], s[12], s[14], s[15]];
}

NSString *DestiniaCrashFps(uint32_t fpsX100) {
    return [NSString stringWithFormat:@"%u,%02u", fpsX100 / 100, fpsX100 % 100];
}

NSString *DestiniaCrashMs(uint32_t x100) { // centesimos de ms
    if (x100 >= 100000)
        return [NSString stringWithFormat:@"%u,%02u s", x100 / 100000, (x100 / 1000) % 100];
    return [NSString stringWithFormat:@"%u ms", x100 / 100];
}

NSString *DestiniaCrashPhaseLine(destinia::CrashPhase phase) {
    if (phase == destinia::CrashPhase::Unknown)
        return @"O que o jogo estava fazendo: não foi possível saber";
    return [NSString stringWithFormat:@"O que o jogo estava fazendo: %s",
        destinia::crashPhaseName(phase)];
}

void DestiniaUncaughtExceptionHandler(NSException *exception) {
    // Fora do contexto de sinal, mas o processo esta morrendo: usa so o
    // escritor seguro do nucleo (sem alocacao no caminho do crash).
    // Depois o runtime levanta SIGABRT; o handler de sinal ve a marca e
    // NAO sobrescreve este registro.
    destinia::crashWriteExceptionRecord(
        [exception.name UTF8String] ?: "",
        [exception.reason UTF8String] ?: "");
}
} // namespace

NSString *DestiniaCrashLogDirectory(void) {
    return [NSHomeDirectory() stringByAppendingPathComponent:@"Documents/Destinia"];
}

BOOL DestiniaCrashLogInstallIOS(int build, NSString *sessionId) {
    NSString *dir = DestiniaCrashLogDirectory();
    NSError *error = nil;
    [[NSFileManager defaultManager] createDirectoryAtPath:dir
                              withIntermediateDirectories:YES attributes:nil error:&error];
    // "0.5.7" e o mesmo literal de versao de DestiniaCloudTelemetry.mm
    // (payload @"0.5.7", build @43 la). Mudar aqui = mudar la.
    const BOOL ok = destinia::crashInstall([dir UTF8String], build, "0.5.7",
                                           [sessionId UTF8String]);
    NSSetUncaughtExceptionHandler(&DestiniaUncaughtExceptionHandler);
    return ok;
}

// Monta a tela a partir do resultado da checagem da sessao anterior.
// Devolve nil quando nao ha nada para mostrar (sem marcador e sem registro).
DestiniaCrashScreen *DestiniaCrashScreenForSession(const destinia::PreviousSession &prev) {
    if (!prev.markerPresent && !prev.hasRecord) return nil;
    DestiniaCrashScreen *screen = [DestiniaCrashScreen new];
    screen.headlineText = @"O jogo fechou sozinho";
    if (prev.hasRecord && std::string(prev.record.type) == "signal") {
        const destinia::CrashRecord &r = prev.record;
        screen.bodyText = [NSString stringWithFormat:
            @"Na última vez, o jogo fechou por causa de um erro interno enquanto você jogava.\n\n"
            @"O que aconteceu: %@.\n\n"
            @"Seu progresso continua guardado — o jogo faz cópia de segurança do save.",
            [NSString stringWithUTF8String:destinia::crashSignalPlainPt(r.signo)]];
        screen.detailText = [NSString stringWithFormat:
            @"Build 0.5.7.%d · %@\n"
            @"Sinal: %@ · endereço %@ · PC %@\n"
            @"Quadro: %u · FPS %@ · pico ARM %@\n"
            @"Último travamento: %u ms\n"
            @"%@",
            r.build, DestiniaCrashDisplayDate(r.timeIso),
            r.signal[0] ? [NSString stringWithUTF8String:r.signal] : @"?",
            r.faultAddr[0] ? [NSString stringWithUTF8String:r.faultAddr] : @"0x0",
            r.pc[0] ? [NSString stringWithUTF8String:r.pc] : @"0x0",
            r.frame, DestiniaCrashFps(r.fpsX100), DestiniaCrashMs(r.armPeakX100),
            r.lastStallMs, DestiniaCrashPhaseLine(r.phase)];
    } else if (prev.hasRecord && std::string(prev.record.type) == "exception") {
        const destinia::CrashRecord &r = prev.record;
        NSString *reason = r.exceptionReason[0]
            ? [NSString stringWithUTF8String:r.exceptionReason] : @"sem motivo registrado";
        screen.bodyText = [NSString stringWithFormat:
            @"Na última vez, o jogo fechou por causa de um erro interno do aplicativo.\n\n"
            @"O que aconteceu: %@ — %@.\n\n"
            @"Seu progresso continua guardado — o jogo faz cópia de segurança do save.",
            r.exceptionName[0] ? [NSString stringWithUTF8String:r.exceptionName] : @"erro interno",
            reason];
        screen.detailText = [NSString stringWithFormat:
            @"Build 0.5.7.%d · %@\n"
            @"Exceção: %@\n"
            @"Quadro: %u · FPS %@ · pico ARM %@\n"
            @"Último travamento: %u ms\n"
            @"%@",
            r.build, DestiniaCrashDisplayDate(r.timeIso),
            r.exceptionName[0] ? [NSString stringWithUTF8String:r.exceptionName] : @"?",
            r.frame, DestiniaCrashFps(r.fpsX100), DestiniaCrashMs(r.armPeakX100),
            r.lastStallMs, DestiniaCrashPhaseLine(r.phase)];
    } else {
        // Saida anormal SEM registro: nao inventar motivo. O quadro e o FPS
        // vem do marcador (atualizado a cada 2 s); sem eles, some a linha.
        NSString *when = prev.markerStarted[0]
            ? DestiniaCrashDisplayDate(prev.markerStarted) : @"data desconhecida";
        NSString *where = prev.markerFrame > 0
            ? [NSString stringWithFormat:@"Quadro: %u · FPS %@ · pico ARM %@\nÚltimo travamento: %u ms",
                prev.markerFrame, DestiniaCrashFps(prev.markerFpsX100),
                DestiniaCrashMs(prev.markerArmPeakX100), prev.markerLastStallMs]
            : @"Quadro: não registrado";
        screen.bodyText =
            @"Na última vez, o jogo fechou sem desligar direito.\n\n"
            @"Não foi registrado um erro interno — o app foi fechado pelo sistema ou à força. "
            @"Isso pode acontecer quando o iPhone precisa de memória ou quando o app é fechado na lista de apps.\n\n"
            @"Seu progresso continua guardado — o jogo faz cópia de segurança do save.";
        screen.detailText = [NSString stringWithFormat:
            @"Build 0.5.7.%d · %@\n"
            @"Sem registro de erro interno\n"
            @"%@",
            prev.markerBuild, when, where];
    }
    return screen;
}

#pragma mark - Tela de crash

@implementation DestiniaCrashScreen
@synthesize closeHandler = _closeHandler;

- (void)viewDidLoad {
    [super viewDidLoad];
    self.view.backgroundColor = [UIColor blackColor];
    UIScrollView *scroll = [[UIScrollView alloc] init];
    scroll.translatesAutoresizingMaskIntoConstraints = NO;
    [self.view addSubview:scroll];
    UILayoutGuide *safe = self.view.safeAreaLayoutGuide;
    [NSLayoutConstraint activateConstraints:@[
        [scroll.topAnchor constraintEqualToAnchor:safe.topAnchor],
        [scroll.bottomAnchor constraintEqualToAnchor:safe.bottomAnchor],
        [scroll.leadingAnchor constraintEqualToAnchor:safe.leadingAnchor],
        [scroll.trailingAnchor constraintEqualToAnchor:safe.trailingAnchor]]];
    UIStackView *stack = [[UIStackView alloc] init];
    stack.axis = UILayoutConstraintAxisVertical;
    stack.spacing = 12;
    stack.layoutMargins = UIEdgeInsetsMake(16, 16, 16, 16);
    stack.layoutMarginsRelativeArrangement = YES;
    stack.translatesAutoresizingMaskIntoConstraints = NO;
    [scroll addSubview:stack];
    [NSLayoutConstraint activateConstraints:@[
        [stack.topAnchor constraintEqualToAnchor:scroll.contentLayoutGuide.topAnchor],
        [stack.bottomAnchor constraintEqualToAnchor:scroll.contentLayoutGuide.bottomAnchor],
        [stack.leadingAnchor constraintEqualToAnchor:scroll.contentLayoutGuide.leadingAnchor],
        [stack.trailingAnchor constraintEqualToAnchor:scroll.contentLayoutGuide.trailingAnchor],
        [stack.widthAnchor constraintEqualToAnchor:scroll.frameLayoutGuide.widthAnchor]]];

    UILabel *title = [[UILabel alloc] init];
    title.text = self.headlineText ?: @"O jogo fechou sozinho";
    title.font = [UIFont boldSystemFontOfSize:20];
    title.textColor = [UIColor whiteColor];
    title.numberOfLines = 0;
    [stack addArrangedSubview:title];

    UILabel *body = [[UILabel alloc] init];
    body.text = self.bodyText ?: @"";
    body.font = [UIFont systemFontOfSize:15];
    body.textColor = [UIColor whiteColor];
    body.numberOfLines = 0;
    [stack addArrangedSubview:body];

    UILabel *detail = [[UILabel alloc] init];
    detail.text = self.detailText ?: @"";
    detail.font = [UIFont monospacedSystemFontOfSize:12 weight:UIFontWeightMedium];
    detail.textColor = [UIColor colorWithWhite:0.85 alpha:1];
    detail.numberOfLines = 0;
    [stack addArrangedSubview:detail];

    UIButton *report = [UIButton buttonWithType:UIButtonTypeSystem];
    [report setTitle:@"Ver relatório" forState:UIControlStateNormal];
    report.titleLabel.font = [UIFont boldSystemFontOfSize:15];
    [report setTitleColor:UIColor.whiteColor forState:UIControlStateNormal];
    report.backgroundColor = [[UIColor whiteColor] colorWithAlphaComponent:0.12];
    report.layer.cornerRadius = 8;
    [report.heightAnchor constraintEqualToConstant:44].active = YES;
    [report addTarget:self action:@selector(reportTapped) forControlEvents:UIControlEventTouchUpInside];
    [stack addArrangedSubview:report];

    UIButton *close = [UIButton buttonWithType:UIButtonTypeSystem];
    [close setTitle:@"Fechar" forState:UIControlStateNormal];
    close.titleLabel.font = [UIFont boldSystemFontOfSize:15];
    [close setTitleColor:UIColor.whiteColor forState:UIControlStateNormal];
    close.backgroundColor = [[UIColor whiteColor] colorWithAlphaComponent:0.12];
    close.layer.cornerRadius = 8;
    [close.heightAnchor constraintEqualToConstant:44].active = YES;
    [close addTarget:self action:@selector(closeTapped) forControlEvents:UIControlEventTouchUpInside];
    [stack addArrangedSubview:close];
}

- (void)reportTapped {
    if (self.openReport) self.openReport();
}

- (void)closeTapped {
    if (self.closeHandler) self.closeHandler();
    else [self dismissViewControllerAnimated:YES completion:nil];
}

@end
