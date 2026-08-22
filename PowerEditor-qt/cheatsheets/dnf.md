# DNF Cheatsheet

> Gerenciador de pacotes do Fedora, RHEL, CentOS Stream, Rocky e AlmaLinux.
> No Fedora 41+ o binário padrão é o **DNF5** (`/usr/bin/dnf` aponta para `dnf5`);
> RHEL/Rocky/Alma 8 e 9 ainda usam **DNF4**. A maioria dos comandos abaixo é igual
> nas duas versões; onde muda, está sinalizado.

## Buscar e informar
```bash
dnf search termo                  # busca por nome/descrição
dnf search all termo              # busca mais ampla
dnf info pacote                   # versão, tamanho, descrição
dnf list installed                # tudo que está instalado
dnf list available                # disponível nos repos
dnf list installed 'php*'         # com glob
dnf provides /usr/bin/htop        # qual pacote fornece este arquivo
dnf provides '*/nginx.conf'       # idem, por padrão de caminho
dnf repoquery --list pacote       # arquivos que o pacote instala
dnf repoquery --requires pacote   # dependências
dnf repoquery --whatrequires zlib # quem depende disto
```

## Instalar e remover
```bash
dnf install nginx git vim         # vários de uma vez
dnf install ./pacote-local.rpm    # rpm baixado (resolve deps)
dnf install 'nginx-1.26.*'        # versão específica
dnf remove nginx                  # remove (mantém deps de outros)
dnf autoremove                    # limpa deps órfãs
dnf reinstall nginx               # reinstala mesma versão
dnf downgrade nginx               # volta versão anterior
dnf swap pacoteA pacoteB          # troca um pelo outro numa transação
```

## Atualizar
```bash
dnf check-update                  # lista o que tem update (não aplica)
dnf upgrade                       # atualiza tudo
dnf upgrade nginx                 # só um pacote
dnf upgrade --refresh             # ignora cache e revalida metadados
dnf distro-sync                   # alinha versões ao estado do repo
dnf needs-restarting              # processos rodando código antigo
dnf needs-restarting -r           # precisa reiniciar a máquina? (0=não)
```

## Histórico e desfazer
```bash
dnf history                       # lista transações com ID
dnf history info 42               # detalhe da transação 42
dnf history undo 42               # reverte a transação 42
dnf history redo 42               # refaz
dnf history rollback 42           # volta o sistema ao estado pós-tx 42
```

## Repositórios
```bash
dnf repolist                      # repos habilitados
dnf repolist --all                # inclui desabilitados
dnf install pacote --enablerepo=epel   # habilita repo só nesta tx

# DNF4 (RHEL/Rocky/Alma 8-9), via dnf-plugins-core:
dnf config-manager --add-repo https://exemplo.com/repo.repo
dnf config-manager --set-enabled  nome-repo
dnf config-manager --set-disabled nome-repo

# DNF5 (Fedora 41+): a sintaxe do config-manager mudou
dnf config-manager addrepo --from-repofile=https://exemplo.com/repo.repo
dnf config-manager setopt nome-repo.enabled=1
dnf config-manager setopt nome-repo.enabled=0

# COPR (repos da comunidade Fedora)
dnf copr enable usuario/projeto
```

## Grupos
```bash
dnf group list                    # grupos disponíveis
dnf group info "Development Tools"
dnf group install "Development Tools"
dnf group remove "Development Tools"
```

## Limpeza e cache
```bash
dnf clean all                     # apaga cache de metadados e pacotes
dnf makecache                     # baixa metadados antecipadamente
dnf clean packages                # só os .rpm baixados
```

## Marcar origem do pacote
```bash
# DNF4
dnf mark install pacote           # passa a tratar como instalado pelo usuário
dnf mark remove  pacote           # passa a tratar como dependência (autoremovível)
# DNF5
dnf mark user pacote
dnf mark dependency pacote
```

## Atualização de versão major (Fedora)
```bash
# precisa do plugin system-upgrade
dnf install dnf-plugin-system-upgrade        # DNF4
dnf system-upgrade download --releasever=42
dnf system-upgrade reboot                    # reinicia e aplica offline
```

## Atualizações automáticas
```bash
# DNF4: pacote dnf-automatic
# DNF5: integrado como dnf5-automatic
# configurar política em /etc/dnf/automatic.conf
#   apply_updates = yes   (aplica) ou no (só baixa/notifica)
systemctl enable --now dnf-automatic.timer
```

## Módulos (legado, em remoção)
```bash
# Modularidade (AppStream) ainda usada em RHEL/Rocky/Alma 8-9:
dnf module list
dnf module list nodejs
dnf module enable  nodejs:20
dnf module install nodejs:20/common
dnf module reset   nodejs
```
> **Atenção:** a modularidade foi descontinuada no Fedora (infra retirada a partir
> do F39) e está marcada como *deprecated* no DNF, que mantém apenas enable/disable
> básico. Em sistemas Fedora recentes, prefira pacotes não-modulares. Em RHEL/derivados
> 8 e 9 ainda é o caminho normal para versões alternativas (ex.: `nodejs`, `postgresql`).

## Caveats
- DNF4 e DNF5 **não compartilham histórico**: transações feitas por um não aparecem no `history` do outro. Em sistema migrado, use só um.
- A partir do DNF mais recente, os *filelists* não são baixados por padrão; `dnf provides` por caminho de arquivo pode exigir `dnf makecache` ou `--setopt=optional_metadata_types=filelists`.
- `dnf upgrade` e `dnf update` são equivalentes (`update` é alias), mas `upgrade` é a forma canônica.

## Companheiros
- `rpm -qa`, `rpm -qi`, `rpm -ql`, `rpm -qf arquivo` para consultas diretas no banco RPM.
- `dnf5` explicitamente, caso queira o novo binário num sistema que ainda tem DNF4 instalado em paralelo (`dnf-3`/`dnf4`).
