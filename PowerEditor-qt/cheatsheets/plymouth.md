# Plymouth Cheatsheet (Fedora 44)

Tela de splash gráfica do boot. Renderiza via KMS/DRM antes do display manager. Foco: configurar tema, validar e prever sem reiniciar.

## Onde vivem as coisas
```
/usr/share/plymouth/themes/        temas instalados (uma pasta por tema)
/etc/plymouth/plymouthd.conf        config do sistema (o que você edita)
/usr/share/plymouth/plymouthd.defaults   defaults (não edite)
```
Cada tema tem um arquivo `NOME.plymouth` com a seção `[Plymouth Theme]` e `ModuleName=` (script, two-step, spinner, throbgress, fade-in...).

## Listar e ver o tema atual
```bash
plymouth-set-default-theme -l          # lista temas instalados
ls /usr/share/plymouth/themes          # equivalente
plymouth-set-default-theme             # sem args: imprime o tema padrão atual
```
Padrão no Fedora Workstation: `bgrt` (usa o logo do firmware/OEM via ACPI BGRT e cai no spinner).

## Instalar temas do repositório
```bash
dnf search plymouth-theme              # temas empacotados
sudo dnf install plymouth-theme-spinfinity
sudo dnf install plymouth-theme-hexa_2   # exemplo de terceiros já empacotado
```
Tema baixado manualmente: copie a pasta para `/usr/share/plymouth/themes/` e garanta o `.plymouth` dentro dela.

## Configurar (dois caminhos equivalentes)

### Caminho A: comando (recomendado)
```bash
sudo plymouth-set-default-theme -R spinner
```
O `-R` reconstrói o initramfs automaticamente. Sem ele, o tema não aparece no próximo boot.

### Caminho B: editar config + rebuild manual
```bash
sudo tee /etc/plymouth/plymouthd.conf >/dev/null <<'EOF'
[Daemon]
Theme=spinner
ShowDelay=0
EOF

sudo dracut -f                         # reconstrói o initramfs atual
sudo dracut -f --regenerate-all        # reconstrói para todos os kernels
```
`ShowDelay=N` evita o flicker do splash em boot rápido: só mostra o gráfico depois de N segundos (deixe 0 se quiser sempre ver).

## Pré-requisito no kernel: `rhgb quiet`
O splash só aparece no boot com `rhgb` (red hat graphical boot) na linha de comando do kernel.
```bash
cat /proc/cmdline                      # confira se rhgb e quiet estão lá
grubby --info=ALL | grep args          # ver args por kernel

# adicionar em todos os kernels (persistente)
sudo grubby --update-kernel=ALL --args="rhgb quiet"
# remover
sudo grubby --update-kernel=ALL --remove-args="rhgb quiet"
```
Sem `rhgb` você vê os logs do boot em vez do tema. Editar `grub.cfg` na mão não sobrevive a `grub2-mkconfig`; use `grubby` (ou `/etc/default/grub` + regeneração).

## Validar (sem reiniciar)
```bash
# tema padrão configurado
plymouth-set-default-theme

# o initramfs realmente contém o tema? (lsinitrd lista o conteúdo)
sudo lsinitrd | grep -i plymouth
sudo lsinitrd | grep spinner           # troque pelo nome do seu tema

# args do kernel presentes
cat /proc/cmdline | grep -o 'rhgb\|quiet'

# daemon rodando? (útil durante teste)
plymouth --ping && echo "daemon ativo" || echo "daemon parado"
systemctl status plymouth-start.service
```

## Visualizar o tema aplicado SEM reiniciar
O jeito canônico: sobe o daemon, manda mostrar o splash, espera, encerra.
```bash
sudo plymouthd ; sudo plymouth --show-splash ; sleep 8 ; sudo plymouth --quit
```
Ele ocupa a tela cheia por 8 segundos e sai sozinho. Ajuste o `sleep`.

Para ver a barra de progresso/animação evoluindo (temas que reagem a eventos):
```bash
sudo plymouthd ; sudo plymouth --show-splash ; \
for ((i=0; i<10; i++)); do sudo plymouth --update=test$i ; sleep 1 ; done ; \
sudo plymouth --quit
```

Mensagens e progresso manuais (com o splash já na tela):
```bash
sudo plymouth message --text="Testando NetSat"
sudo plymouth system-update --progress=50
sudo plymouth --update=teste
```

### Caveat no Fedora 44 (Wayland)
O `--show-splash` desenha no DRM/console. Com o compositor Wayland segurando o DRM master, o preview pode não aparecer sobre o desktop ou conflitar. Se não renderizar na sessão gráfica, troque para um VT livre e rode lá:
```
Ctrl+Alt+F3          # vai para um terminal virtual (login texto)
# rode o one-liner do plymouthd aqui
Ctrl+Alt+F2 (ou F1)  # volta para a sessão gráfica
```
Alternativa em janela: o pacote `plymouth-x11` fornecia um renderizador X11 para prever dentro de uma janela, mas em sessão Wayland pura ele não ajuda; disponibilidade varia por versão, então trate como plano B, não principal.

## Fluxo completo (trocar e conferir)
```bash
plymouth-set-default-theme -l                       # ver opções
sudo dnf install plymouth-theme-spinfinity          # instalar se faltar
sudo plymouth-set-default-theme -R spinfinity       # aplicar + rebuild
sudo lsinitrd | grep spinfinity                     # validar no initramfs
sudo plymouthd ; sudo plymouth --show-splash ; sleep 8 ; sudo plymouth --quit  # prever
# só então reinicie de verdade, se quiser confirmar no boot real
```

## Debug quando o tema não aparece no boot
```bash
# 1. faltou rhgb?
cat /proc/cmdline

# 2. initramfs não foi reconstruído após a troca?
sudo dracut -f

# 3. log de debug do plymouth
sudo plymouthd --debug --debug-file=/tmp/ply.log ; sudo plymouth --show-splash ; \
  sleep 3 ; sudo plymouth --quit ; less /tmp/ply.log

# 4. driver proprietário sem KMS derruba o splash (NVIDIA antigo etc.)
#    confirme modeset ativo; sem KMS o Plymouth cai para modo texto
```

## Anatomia mínima de um tema custom (two-step/spinner-like)
```
/usr/share/plymouth/themes/meutema/
├── meutema.plymouth        # metadados
├── meutema.script          # lógica (se ModuleName=script)
├── background.png
└── progress-*.png          # frames da animação
```
```ini
# meutema.plymouth
[Plymouth Theme]
Name=MeuTema
Description=Tema custom
ModuleName=script

[script]
ImageDir=/usr/share/plymouth/themes/meutema
ScriptFile=/usr/share/plymouth/themes/meutema/meutema.script
```
Depois de criar: `sudo plymouth-set-default-theme -R meutema`.
```
