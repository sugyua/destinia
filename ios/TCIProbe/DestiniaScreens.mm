#import "DestiniaScreens.h"
#import "DestiniaCloudTelemetry.h"
#include "destinia_settings.h"
#include "DestiniaSound.h"

// Implementacao das telas nativas (Fase 5).
//
// Tudo aqui usa APIs do iOS 8/9 ou mais antigas (alvo do workflow: iOS 15.0):
// UIViewController, UIScrollView, UIStackView, UITextField, UISlider,
// UISwitch, UIAlertController nao e usado aqui (o alerta antigo continua em
// DestiniaCloudTelemetry.h como reserva).
//
// O jogo e pausado enquanto uma tela esta aberta: o AppDelegate incrementa
// um contador ao apresentar e decrementa ao fechar (closeHandler). As telas
// sao modais de tela cheia e so fecham pelo botao "Fechar".

#pragma mark - Base

@interface DestiniaScreenBase ()
@property (nonatomic,strong) UIScrollView *scrollView;
@property (nonatomic,strong) UIStackView *stackView;
- (void)setupScreenWithTitle:(NSString *)title;
- (UIButton *)addButtonWithTitle:(NSString *)title action:(SEL)action;
- (UIButton *)addDestructiveButtonWithTitle:(NSString *)title action:(SEL)action;
- (UILabel *)addLabelWithText:(NSString *)text font:(UIFont *)font;
- (void)addCloseButton;
- (void)closeTapped;
@end

@implementation DestiniaScreenBase

// Propriedade do protocolo DestiniaNativeScreen: precisa de synthesize
// explicito (o compilador nao sintetiza sozinho propriedade de protocolo).
@synthesize closeHandler = _closeHandler;

- (void)setupScreenWithTitle:(NSString *)title {
    self.view.backgroundColor = [UIColor blackColor];
    self.scrollView = [[UIScrollView alloc] init];
    self.scrollView.translatesAutoresizingMaskIntoConstraints = NO;
    [self.view addSubview:self.scrollView];
    UILayoutGuide *safe = self.view.safeAreaLayoutGuide;
    [NSLayoutConstraint activateConstraints:@[
        [self.scrollView.topAnchor constraintEqualToAnchor:safe.topAnchor],
        [self.scrollView.bottomAnchor constraintEqualToAnchor:safe.bottomAnchor],
        [self.scrollView.leadingAnchor constraintEqualToAnchor:safe.leadingAnchor],
        [self.scrollView.trailingAnchor constraintEqualToAnchor:safe.trailingAnchor]]];
    self.stackView = [[UIStackView alloc] init];
    self.stackView.axis = UILayoutConstraintAxisVertical;
    self.stackView.spacing = 12;
    self.stackView.layoutMargins = UIEdgeInsetsMake(16, 16, 16, 16);
    self.stackView.layoutMarginsRelativeArrangement = YES;
    self.stackView.translatesAutoresizingMaskIntoConstraints = NO;
    [self.scrollView addSubview:self.stackView];
    [NSLayoutConstraint activateConstraints:@[
        [self.stackView.topAnchor constraintEqualToAnchor:self.scrollView.contentLayoutGuide.topAnchor],
        [self.stackView.bottomAnchor constraintEqualToAnchor:self.scrollView.contentLayoutGuide.bottomAnchor],
        [self.stackView.leadingAnchor constraintEqualToAnchor:self.scrollView.contentLayoutGuide.leadingAnchor],
        [self.stackView.trailingAnchor constraintEqualToAnchor:self.scrollView.contentLayoutGuide.trailingAnchor],
        [self.stackView.widthAnchor constraintEqualToAnchor:self.scrollView.frameLayoutGuide.widthAnchor]]];
    UILabel *titleLabel = [self addLabelWithText:title font:[UIFont boldSystemFontOfSize:20]];
    titleLabel.textColor = [UIColor whiteColor];
}

- (UIButton *)makeButtonWithTitle:(NSString *)title destructive:(BOOL)destructive {
    UIButton *button = [UIButton buttonWithType:UIButtonTypeSystem];
    [button setTitle:title forState:UIControlStateNormal];
    button.titleLabel.font = [UIFont boldSystemFontOfSize:15];
    [button setTitleColor:destructive ? [UIColor colorWithRed:1.0 green:0.45 blue:0.4 alpha:1.0] : UIColor.whiteColor forState:UIControlStateNormal];
    button.backgroundColor = [[UIColor whiteColor] colorWithAlphaComponent:0.12];
    button.layer.cornerRadius = 8;
    [button.heightAnchor constraintEqualToConstant:44].active = YES;
    return button;
}

- (UIButton *)addButtonWithTitle:(NSString *)title action:(SEL)action {
    UIButton *button = [self makeButtonWithTitle:title destructive:NO];
    [button addTarget:self action:action forControlEvents:UIControlEventTouchUpInside];
    [self.stackView addArrangedSubview:button];
    return button;
}

- (UIButton *)addDestructiveButtonWithTitle:(NSString *)title action:(SEL)action {
    UIButton *button = [self makeButtonWithTitle:title destructive:YES];
    [button addTarget:self action:action forControlEvents:UIControlEventTouchUpInside];
    [self.stackView addArrangedSubview:button];
    return button;
}

- (UILabel *)addLabelWithText:(NSString *)text font:(UIFont *)font {
    UILabel *label = [[UILabel alloc] init];
    label.text = text;
    label.font = font;
    label.textColor = [UIColor whiteColor];
    label.numberOfLines = 0;
    [self.stackView addArrangedSubview:label];
    return label;
}

- (void)addCloseButton {
    [self addButtonWithTitle:@"Fechar e voltar ao jogo" action:@selector(closeTapped)];
}

- (void)closeTapped {
    if (self.closeHandler) {
        self.closeHandler();
    } else {
        [self dismissViewControllerAnimated:YES completion:nil];
    }
}

@end

#pragma mark - Tela (a): status da telemetria

@implementation DestiniaTelemetryScreen {
    DestiniaCloudTelemetry *_telemetry;
    UITextField *_urlField;
    UITextField *_tokenField;
    UILabel *_statusLabel;
    UILabel *_resultLabel;
    UIButton *_testButton;
}

- (instancetype)initWithTelemetry:(DestiniaCloudTelemetry *)telemetry {
    if ((self = [super initWithNibName:nil bundle:nil])) {
        _telemetry = telemetry;
    }
    return self;
}

- (void)viewDidLoad {
    [super viewDidLoad];
    [self setupScreenWithTitle:@"Telemetria"];
    _statusLabel = [self addLabelWithText:@""
                                     font:[UIFont monospacedSystemFontOfSize:12 weight:UIFontWeightMedium]];
    _urlField = [[UITextField alloc] init];
    _urlField.placeholder = @"URL HTTPS do Apps Script /exec";
    _urlField.borderStyle = UITextBorderStyleRoundedRect;
    _urlField.autocapitalizationType = UITextAutocapitalizationTypeNone;
    _urlField.autocorrectionType = UITextAutocorrectionTypeNo;
    _urlField.keyboardType = UIKeyboardTypeURL;
    _urlField.clearButtonMode = UITextFieldViewModeWhileEditing;
    [_urlField.heightAnchor constraintEqualToConstant:44].active = YES;
    [self.stackView addArrangedSubview:_urlField];
    _tokenField = [[UITextField alloc] init];
    _tokenField.placeholder = @"Token dedicado";
    _tokenField.borderStyle = UITextBorderStyleRoundedRect;
    _tokenField.secureTextEntry = YES;
    _tokenField.autocapitalizationType = UITextAutocapitalizationTypeNone;
    _tokenField.autocorrectionType = UITextAutocorrectionTypeNo;
    _tokenField.clearButtonMode = UITextFieldViewModeWhileEditing;
    [_tokenField.heightAnchor constraintEqualToConstant:44].active = YES;
    [self.stackView addArrangedSubview:_tokenField];
    _resultLabel = [self addLabelWithText:@""
                                     font:[UIFont systemFontOfSize:13 weight:UIFontWeightMedium]];
    _testButton = [self addButtonWithTitle:@"Testar e ativar" action:@selector(testTapped)];
    [self addButtonWithTitle:@"Escanear QR Code" action:@selector(scanTapped)];
    [self addButtonWithTitle:@"Colar configuracao JSON" action:@selector(pasteTapped)];
    [self addDestructiveButtonWithTitle:@"Desativar envio" action:@selector(disableTapped)];
    [self addButtonWithTitle:@"Relatorio de desempenho" action:@selector(reportTapped)];
    [self addButtonWithTitle:@"Ajustes" action:@selector(settingsTapped)];
    [self addCloseButton];
    UITapGestureRecognizer *dismissKeyboard =
        [[UITapGestureRecognizer alloc] initWithTarget:self action:@selector(dismissKeyboard)];
    dismissKeyboard.cancelsTouchesInView = NO;
    [self.view addGestureRecognizer:dismissKeyboard];
}

- (void)viewWillAppear:(BOOL)animated {
    [super viewWillAppear:animated];
    [self refreshStatus];
    [[NSNotificationCenter defaultCenter] addObserver:self selector:@selector(keyboardWillShow:) name:UIKeyboardWillShowNotification object:nil];
    [[NSNotificationCenter defaultCenter] addObserver:self selector:@selector(keyboardWillHide:) name:UIKeyboardWillHideNotification object:nil];
}

- (void)viewWillDisappear:(BOOL)animated {
    [super viewWillDisappear:animated];
    [[NSNotificationCenter defaultCenter] removeObserver:self name:UIKeyboardWillShowNotification object:nil];
    [[NSNotificationCenter defaultCenter] removeObserver:self name:UIKeyboardWillHideNotification object:nil];
}

- (void)dismissKeyboard { [self.view endEditing:YES]; }

- (void)keyboardWillShow:(NSNotification *)note {
    CGRect frame = [note.userInfo[UIKeyboardFrameEndUserInfoKey] CGRectValue];
    CGFloat height = [self.view convertRect:frame fromView:nil].size.height;
    self.scrollView.contentInset = UIEdgeInsetsMake(0, 0, height, 0);
    self.scrollView.scrollIndicatorInsets = self.scrollView.contentInset;
}

- (void)keyboardWillHide:(NSNotification *)note {
    self.scrollView.contentInset = UIEdgeInsetsZero;
    self.scrollView.scrollIndicatorInsets = UIEdgeInsetsZero;
}

- (void)refreshStatus {
    _statusLabel.text = [NSString stringWithFormat:@"%@\n%@",
        [_telemetry shortCloudStatus], [_telemetry detailedStatus]];
    _urlField.text = [_telemetry currentEndpoint];
    _tokenField.text = [_telemetry currentToken];
}

- (void)showTestResult:(BOOL)ok message:(NSString *)message {
    _resultLabel.text = message;
    _resultLabel.textColor = ok ? [UIColor colorWithRed:0.6 green:1.0 blue:0.7 alpha:1.0]
                                : [UIColor colorWithRed:1.0 green:0.6 blue:0.55 alpha:1.0];
    [self refreshStatus];
}

- (NSString *)trimmed:(NSString *)value {
    return [value stringByTrimmingCharactersInSet:NSCharacterSet.whitespaceAndNewlineCharacterSet];
}

- (void)testTapped {
    NSString *endpoint = [self trimmed:_urlField.text ?: @""];
    NSString *token = [self trimmed:_tokenField.text ?: @""];
    _testButton.enabled = NO;
    _resultLabel.text = @"Testando conexao...";
    _resultLabel.textColor = [UIColor whiteColor];
    __weak DestiniaTelemetryScreen *weakSelf = self;
    [_telemetry testEndpoint:endpoint token:token completion:^(BOOL ok, NSString *message) {
        DestiniaTelemetryScreen *strongSelf = weakSelf;
        if (!strongSelf) return;
        strongSelf->_testButton.enabled = YES;
        [strongSelf showTestResult:ok message:message];
    }];
}

- (void)applyImportedConfig:(NSString *)value {
    __weak DestiniaTelemetryScreen *weakSelf = self;
    [_telemetry importConfigString:value completion:^(BOOL ok, NSString *message) {
        DestiniaTelemetryScreen *strongSelf = weakSelf;
        if (!strongSelf) return;
        [strongSelf showTestResult:ok message:message];
    }];
}

- (void)scanTapped {
    DestiniaQRScanner *scanner = [DestiniaQRScanner new];
    scanner.modalPresentationStyle = UIModalPresentationFullScreen;
    __weak DestiniaTelemetryScreen *weakSelf = self;
    scanner.result = ^(NSString *value) {
        DestiniaTelemetryScreen *strongSelf = weakSelf;
        if (!strongSelf || !value.length) return;
        [strongSelf applyImportedConfig:value];
    };
    [self presentViewController:scanner animated:YES completion:nil];
}

- (void)pasteTapped {
    NSString *value = UIPasteboard.generalPasteboard.string ?: @"";
    [self applyImportedConfig:value];
}

- (void)disableTapped {
    [_telemetry disableSending];
    [self showTestResult:YES message:@"Envio desativado."];
}

- (void)reportTapped { if (self.openReport) self.openReport(); }
- (void)settingsTapped { if (self.openSettings) self.openSettings(); }

@end

#pragma mark - Tela (b): relatorio de desempenho

@implementation DestiniaPerformanceScreen {
    UILabel *_textLabel;
    NSTimer *_timer;
}

- (void)viewDidLoad {
    [super viewDidLoad];
    [self setupScreenWithTitle:@"Relatorio de desempenho"];
    _textLabel = [self addLabelWithText:@"Coletando dados..."
                                   font:[UIFont monospacedSystemFontOfSize:12 weight:UIFontWeightMedium]];
    [self addButtonWithTitle:@"Exportar relatorio" action:@selector(exportTapped:)];
    [self addCloseButton];
}

- (void)viewWillAppear:(BOOL)animated {
    [super viewWillAppear:animated];
    [self refresh];
    _timer = [NSTimer scheduledTimerWithTimeInterval:1.0 target:self selector:@selector(refresh) userInfo:nil repeats:YES];
}

- (void)viewWillDisappear:(BOOL)animated {
    [super viewWillDisappear:animated];
    [_timer invalidate];
    _timer = nil;
}

- (void)refresh {
    NSString *snapshot = self.snapshotProvider ? self.snapshotProvider() : nil;
    _textLabel.text = snapshot.length ? snapshot : @"Coletando dados...";
}

- (void)exportTapped:(UIButton *)sender {
    if (self.exportReport) self.exportReport(sender);
}

@end

#pragma mark - Tela (c): configuracoes

@implementation DestiniaSettingsScreen {
    UISlider *_musicSlider;
    UISlider *_effectsSlider;
    UILabel *_musicValueLabel;
    UILabel *_effectsValueLabel;
    UISwitch *_metricsSwitch;
    UISwitch *_nativeSwitch;
}

- (NSInteger)storedVolumeForKey:(NSString *)key {
    NSUserDefaults *defaults = NSUserDefaults.standardUserDefaults;
    if (![defaults objectForKey:key]) return destinia::DestiniaSettings::kDefaultMusicVolume;
    return destinia::DestiniaSettings::clampVolume((int)[defaults integerForKey:key]);
}

- (void)viewDidLoad {
    [super viewDidLoad];
    [self setupScreenWithTitle:@"Ajustes"];
    [self addLabelWithText:@"SOM" font:[UIFont boldSystemFontOfSize:14]];
    [self addLabelWithText:@"Musica e efeitos de 0 a 5 (padrao 3). O menu de opcoes do proprio jogo tambem manda aqui e o nivel fica salvo entre aberturas; estes controles sao a reserva e valem na hora."
                      font:[UIFont systemFontOfSize:13]];
    UILabel *musicValueLabel = nil;
    _musicSlider = [self addVolumeRowWithTitle:@"Musica" value:[self storedVolumeForKey:DESTINIA_SETTINGS_MUSIC_VOLUME_KEY] valueLabel:&musicValueLabel];
    _musicValueLabel = musicValueLabel;
    UILabel *effectsValueLabel = nil;
    _effectsSlider = [self addVolumeRowWithTitle:@"Efeitos" value:[self storedVolumeForKey:DESTINIA_SETTINGS_EFFECTS_VOLUME_KEY] valueLabel:&effectsValueLabel];
    _effectsValueLabel = effectsValueLabel;
    // Build 73: sliders ligados como reserva. Mostram o nivel atual do
    // gerenciador de som (que o menu do jogo tambem atualiza) e mexer
    // aqui aplica na hora e persiste nas mesmas chaves.
    _musicSlider.value = (float)destinia::SoundManager::shared().musicLevel();
    _musicValueLabel.text = [NSString stringWithFormat:@"%d",
        destinia::SoundManager::shared().musicLevel()];
    _effectsSlider.value = (float)destinia::SoundManager::shared().effectsLevel();
    _effectsValueLabel.text = [NSString stringWithFormat:@"%d",
        destinia::SoundManager::shared().effectsLevel()];
    [_musicSlider addTarget:self action:@selector(musicSliderChanged:)
           forControlEvents:UIControlEventValueChanged];
    [_effectsSlider addTarget:self action:@selector(effectsSliderChanged:)
             forControlEvents:UIControlEventValueChanged];
    [self addLabelWithText:@"TELA" font:[UIFont boldSystemFontOfSize:14]];
    _metricsSwitch = [self addSwitchRowWithTitle:@"Mostrar metricas na tela (FPS)" initialValue:self.metricsVisible action:@selector(metricsSwitchChanged:)];
    _nativeSwitch = [self addSwitchRowWithTitle:@"Usar telas nativas" initialValue:[self nativeScreensEnabled] action:@selector(nativeSwitchChanged:)];
#if !DESTINIA_NATIVE_SCREENS
    // Compilado com as telas desligadas: o interruptor mostra desligado e
    // nao deixa ligar (a chave de compilacao manda mais que o ajuste).
    _nativeSwitch.enabled = NO;
    _nativeSwitch.alpha = 0.5;
#endif
    [self addLabelWithText:@"Desligado: o botao NUVEM e o gesto escondido voltam a abrir o alerta antigo de telemetria."
                      font:[UIFont systemFontOfSize:13]];
    [self addLabelWithText:@"SOBRE" font:[UIFont boldSystemFontOfSize:14]];
    [self addLabelWithText:@"Destinia iOS 0.5.7 — telas nativas (Fase 5).\nO jogo continua a 16 FPS. Abrir uma tela pausa o jogo; ao fechar, o jogo volta sem perder o save."
                      font:[UIFont systemFontOfSize:13]];
    [self addCloseButton];
}

- (void)musicSliderChanged:(UISlider *)slider {
    NSInteger level = destinia::DestiniaSettings::clampVolume(
        (int)lroundf(slider.value));
    slider.value = (float)level;
    _musicValueLabel.text = [NSString stringWithFormat:@"%ld", (long)level];
    destinia::SoundManager::shared().setVolume(1, (int)level, 5);
}

- (void)effectsSliderChanged:(UISlider *)slider {
    NSInteger level = destinia::DestiniaSettings::clampVolume(
        (int)lroundf(slider.value));
    slider.value = (float)level;
    _effectsValueLabel.text = [NSString stringWithFormat:@"%ld", (long)level];
    destinia::SoundManager::shared().setVolume(0, (int)level, 5);
}

- (UISlider *)addVolumeRowWithTitle:(NSString *)title value:(NSInteger)value valueLabel:(UILabel **)outLabel {
    UIStackView *row = [[UIStackView alloc] init];
    row.axis = UILayoutConstraintAxisHorizontal;
    row.spacing = 10;
    row.alignment = UIStackViewAlignmentCenter;
    UILabel *label = [[UILabel alloc] init];
    label.text = title;
    label.font = [UIFont systemFontOfSize:15];
    label.textColor = [UIColor whiteColor];
    [label.widthAnchor constraintEqualToConstant:64].active = YES;
    [row addArrangedSubview:label];
    UISlider *slider = [[UISlider alloc] init];
    slider.minimumValue = destinia::DestiniaSettings::kMinVolume;
    slider.maximumValue = destinia::DestiniaSettings::kMaxVolume;
    slider.value = (float)value;
    [row addArrangedSubview:slider];
    UILabel *valueLabel = [[UILabel alloc] init];
    valueLabel.text = [NSString stringWithFormat:@"%ld", (long)value];
    valueLabel.font = [UIFont monospacedSystemFontOfSize:15 weight:UIFontWeightMedium];
    valueLabel.textColor = [UIColor whiteColor];
    valueLabel.textAlignment = NSTextAlignmentCenter;
    [valueLabel.widthAnchor constraintEqualToConstant:24].active = YES;
    [row addArrangedSubview:valueLabel];
    [self.stackView addArrangedSubview:row];
    *outLabel = valueLabel;
    return slider;
}

- (UISwitch *)addSwitchRowWithTitle:(NSString *)title initialValue:(BOOL)value action:(SEL)action {
    UIStackView *row = [[UIStackView alloc] init];
    row.axis = UILayoutConstraintAxisHorizontal;
    row.spacing = 10;
    row.alignment = UIStackViewAlignmentCenter;
    UILabel *label = [[UILabel alloc] init];
    label.text = title;
    label.font = [UIFont systemFontOfSize:15];
    label.textColor = [UIColor whiteColor];
    label.numberOfLines = 0;
    [row addArrangedSubview:label];
    UISwitch *toggle = [[UISwitch alloc] init];
    toggle.on = value;
    [toggle addTarget:self action:action forControlEvents:UIControlEventValueChanged];
    [row addArrangedSubview:toggle];
    [self.stackView addArrangedSubview:row];
    return toggle;
}

- (BOOL)nativeScreensEnabled {
#if !DESTINIA_NATIVE_SCREENS
    return NO;
#else
    NSUserDefaults *defaults = NSUserDefaults.standardUserDefaults;
    if (![defaults objectForKey:DESTINIA_SCREENS_NATIVE_KEY]) return YES;
    return [defaults boolForKey:DESTINIA_SCREENS_NATIVE_KEY];
#endif
}

- (void)metricsSwitchChanged:(UISwitch *)toggle {
    self.metricsVisible = toggle.on;
    if (self.metricsVisibleChanged) self.metricsVisibleChanged(toggle.on);
}

- (void)nativeSwitchChanged:(UISwitch *)toggle {
    [NSUserDefaults.standardUserDefaults setBool:toggle.on forKey:DESTINIA_SCREENS_NATIVE_KEY];
}

@end
