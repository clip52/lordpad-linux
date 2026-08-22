# sshfs Cheatsheet

> Monta um diretório remoto via SSH como se fosse local, usando FUSE.

> **Status de manutenção:** o projeto upstream (`libfuse/sshfs`) foi declarado **sem
> manutenção** pelos autores; o último release é de 2022 e o issue tracker foi
> desativado. Continua funcional e distribuído pela maioria das distros, mas não
> recebe correções (inclusive de segurança). Para uso novo e sensível, avalie as
> alternativas no fim deste arquivo. Confirme o estado atual antes de adotar em produção.

## Instalação
```bash
sudo dnf install fuse-sshfs       # Fedora/RHEL
sudo apt install sshfs            # Debian/Ubuntu
brew install macfuse              # macOS: precisa do macFUSE + sshfs separado
```

## Montar
```bash
sshfs user@host:/caminho/remoto /ponto/local
sshfs user@host:                 /ponto/local   # ":" vazio = home do usuário remoto
sshfs user@host:/dados ~/remoto -p 2222         # porta SSH alternativa
```

## Opções importantes (-o)
```bash
# Resiliência (quase sempre vale a pena):
-o reconnect                      # reconecta se a sessão cair
-o ServerAliveInterval=15         # ping a cada 15s
-o ServerAliveCountMax=3          # desiste após 3 pings sem resposta

# Identidade e acesso:
-o IdentityFile=~/.ssh/id_ed25519 # chave específica
-o allow_other                    # outros usuários do host acessam o ponto
-o default_permissions            # respeita permissões POSIX locais
-o idmap=user                     # mapeia o UID remoto para o seu localmente

# Performance:
-o cache=yes                      # cache de atributos (padrão na prática)
-o compression=yes                # útil em link lento
-o follow_symlinks                # segue links simbólicos do lado remoto

# exemplo completo:
sshfs user@host:/dados ~/remoto \
  -o reconnect,ServerAliveInterval=15,ServerAliveCountMax=3,IdentityFile=~/.ssh/id_ed25519
```
> `allow_other` exige `user_allow_other` descomentado em `/etc/fuse.conf`.

## Desmontar
```bash
fusermount3 -u ~/remoto           # Linux (libfuse3); use fusermount em libfuse2
umount ~/remoto                   # macOS
```

## Montar via /etc/fstab
```
user@host:/dados  /ponto/local  fuse.sshfs  noauto,x-systemd.automount,_netdev,reconnect,IdentityFile=/home/alice/.ssh/id_ed25519,allow_other  0 0
```
> `_netdev` adia a montagem até a rede subir. `x-systemd.automount` monta sob demanda,
> no primeiro acesso, em vez de no boot (evita travar a inicialização se o host estiver fora).

## Caveats
- Latência manda no resultado: comandos como `ls -R`, `grep -r` e `git status` em árvores grandes ficam lentos por causa do ida-e-volta de cada chamada.
- Sem `reconnect`, quedas de rede deixam o ponto em estado de erro ("Transport endpoint is not connected"); só desmontar e montar de novo resolve.
- Não é substituto de transferência em massa: para copiar muitos/grandes arquivos, `rsync` ou `scp` são mais rápidos e robustos.

## Alternativas (dado o status de manutenção)
- **rclone mount** com backend `sftp`: ativo, mantido, com cache configurável; cobre o mesmo caso de uso.
- **NFS** (idealmente sobre túnel SSH ou VPN) para acesso de rede frequente entre máquinas confiáveis.
- **rsync / scp** quando o objetivo é transferir, não montar.
- Forks da comunidade do sshfs existem, mas verifique manutenção e procedência antes de usar.
