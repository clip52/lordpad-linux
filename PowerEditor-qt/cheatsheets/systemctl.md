# systemctl Cheatsheet

> Controla serviços, units e o estado do sistema sob o systemd. Para logs, o par
> natural é o `journalctl` (seção própria abaixo).

## Estado dos serviços
```bash
systemctl status nginx            # estado + últimas linhas de log
systemctl is-active nginx         # active / inactive / failed
systemctl is-enabled nginx        # enabled / disabled / masked
systemctl is-failed nginx
systemctl list-units --type=service              # services carregados
systemctl list-units --type=service --state=running
systemctl --failed                # só os que falharam
```

## Controlar serviços
```bash
systemctl start   nginx
systemctl stop    nginx
systemctl restart nginx
systemctl reload  nginx           # recarrega config sem derrubar
systemctl reload-or-restart nginx # reload se suportar, senão restart
systemctl kill nginx              # envia SIGTERM aos processos da unit
```

## Habilitar no boot
```bash
systemctl enable  nginx           # ativa no boot (não inicia agora)
systemctl enable --now nginx      # ativa no boot E inicia já
systemctl disable nginx
systemctl disable --now nginx
systemctl mask   nginx            # bloqueia totalmente (nem manual sobe)
systemctl unmask nginx
```

## Inspecionar e customizar units
```bash
systemctl cat nginx               # mostra o arquivo da unit
systemctl show nginx              # todas as propriedades resolvidas
systemctl list-unit-files --type=service   # units instaladas + estado
systemctl list-dependencies nginx
systemctl edit nginx              # cria drop-in (override parcial)
systemctl edit --full nginx       # edita cópia completa da unit
systemctl daemon-reload           # OBRIGATÓRIO após editar arquivos de unit
```

## Logs (journalctl)
```bash
journalctl -u nginx               # logs da unit
journalctl -u nginx -f            # acompanhar ao vivo (follow)
journalctl -u nginx --since "1 hour ago"
journalctl -u nginx -p err        # só prioridade error ou acima
journalctl -b                     # do boot atual
journalctl -b -1                  # do boot anterior
journalctl -xe                    # fim do log + explicações (debug rápido)
journalctl --disk-usage           # quanto o journal ocupa
sudo journalctl --vacuum-time=7d  # mantém só os últimos 7 dias
```

## Targets (equivalente aos antigos runlevels)
```bash
systemctl get-default                       # alvo padrão do boot
systemctl set-default multi-user.target     # sem interface gráfica
systemctl set-default graphical.target      # com interface gráfica
systemctl isolate multi-user.target         # troca de alvo agora
systemctl rescue                            # modo monousuário (manutenção)
systemctl emergency                         # shell mínimo (raiz montada ro)
```

## Timers (alternativa ao cron)
```bash
systemctl list-timers --all        # próximas execuções agendadas
systemctl status backup.timer
# um timer (backup.timer) dispara um service de mesmo nome (backup.service)
```

## Units de usuário (sem root)
```bash
systemctl --user status app.service
systemctl --user enable --now app.service
loginctl enable-linger alice       # mantém units do usuário rodando após logout
```

## Estado do sistema
```bash
systemctl reboot
systemctl poweroff
systemctl suspend
systemctl hibernate
systemctl --no-wall reboot         # sem broadcast aos usuários logados
```

## Template mínimo de service
```ini
# /etc/systemd/system/minhaapp.service
[Unit]
Description=Minha App
After=network-online.target
Wants=network-online.target

[Service]
Type=simple
ExecStart=/usr/local/bin/minhaapp
Restart=on-failure
RestartSec=5
User=app
Environment=PORT=8080

[Install]
WantedBy=multi-user.target
```
```bash
# depois de criar/editar:
systemctl daemon-reload
systemctl enable --now minhaapp
```

## Caveats
- Editou arquivo de unit na mão? **Rode `systemctl daemon-reload` antes de `restart`**, senão o systemd usa a versão antiga em cache.
- `disable` não para o serviço em execução; use `disable --now` (ou `stop` em seguida).
- Prefira `systemctl edit` (drop-in em `/etc/systemd/system/unit.d/`) a editar units de `/usr/lib/systemd/system/`: atualizações de pacote sobrescrevem estas últimas.

## Companheiros
- `journalctl` para logs (acima); `systemd-analyze blame` e `systemd-analyze critical-chain` para tempo de boot.
- `systemd-cgtop` para uso de recursos por unit; `loginctl` para sessões/usuários.
