# mount Cheatsheet

> Montar e gerenciar sistemas de arquivos. Editar `/etc/fstab` errado pode impedir
> o boot; leia a seção de caveats antes de mexer nele.

## Ver o que está montado
```bash
mount                       # tudo (verboso)
findmnt                     # em árvore, legível (preferível)
findmnt /home               # só este ponto de montagem
findmnt --target /caminho   # qual fs cobre este caminho
lsblk -f                    # discos/partições + fstype + UUID + mountpoint
df -hT                      # espaço usado por fs montado
```

## Montar e desmontar
```bash
mount /dev/sdb1 /mnt              # tipo autodetectado
mount -t ext4 /dev/sdb1 /mnt     # tipo explícito
mount -o ro /dev/sdb1 /mnt       # somente leitura
mount -a                         # monta tudo do /etc/fstab que falta
umount /mnt                      # desmonta por ponto
umount /dev/sdb1                 # desmonta por device
umount -l /mnt                   # lazy: solta quando ninguém mais usar
fuser -vm /mnt                   # quem está segurando o ponto (se "busy")
```

## Opções comuns (-o)
```bash
ro          # somente leitura          rw     # leitura e escrita
noexec      # proíbe executar binários nosuid # ignora bit setuid
nodev       # ignora arquivos de device
noatime     # não grava horário de acesso (ganho de performance)
nofail      # no fstab: não trava o boot se o device faltar
defaults    # = rw,suid,dev,exec,auto,nouser,async
# combinar: mount -o rw,noatime,nodev /dev/sdb1 /mnt
```

## /etc/fstab
```
# <device>            <ponto>   <tipo>  <opções>          <dump> <pass>
UUID=abcd-1234        /          ext4   defaults           0      1
UUID=ef56-7890        /home      ext4   defaults,noatime   0      2
/dev/sdb1             /dados     xfs    defaults,nofail    0      2
tmpfs                 /tmp       tmpfs  defaults,size=2G    0      0
```
> `dump`: quase sempre 0. `pass`: ordem do fsck no boot (1 = raiz, 2 = demais, 0 = não checa).

## Identificar por UUID ou LABEL (recomendado no fstab)
```bash
blkid                       # lista UUID e LABEL de cada partição
lsblk -o NAME,UUID,LABEL,FSTYPE
mount UUID=abcd-1234 /mnt
mount LABEL=dados /mnt
```
> Use UUID/LABEL no fstab em vez de `/dev/sdX`: nomes de device podem mudar entre boots.

## Bind mounts (espelhar um diretório em outro lugar)
```bash
mount --bind /origem /destino     # mesmo conteúdo em dois pontos
mount --rbind /origem /destino    # inclui submontagens (recursivo)
# no fstab:
# /origem  /destino  none  bind  0 0
```

## Remontar com novas opções (sem desmontar)
```bash
mount -o remount,rw /            # raiz de ro para rw (modo de recuperação)
mount -o remount,ro /mnt
mount -o remount,noatime /home
```

## ISO / imagem via loop
```bash
mount -o loop imagem.iso /mnt    # monta o conteúdo da ISO
mount -o loop disco.img /mnt
losetup -a                       # ver loops em uso
umount /mnt
```

## tmpfs (RAM)
```bash
mount -t tmpfs -o size=512M tmpfs /mnt/ram   # diretório em memória
```

## Integração com systemd
```bash
systemctl daemon-reload          # após editar /etc/fstab
findmnt --verify                 # valida o fstab antes do boot
# opções de fstab úteis:
#   x-systemd.automount  -> monta sob demanda no primeiro acesso
#   x-systemd.device-timeout=10  -> não espera device para sempre
```

## Caveats
- Depois de editar `/etc/fstab`, **teste com `mount -a` (ou `findmnt --verify`) antes de reiniciar.** Uma entrada inválida pode deixar a máquina presa no boot.
- Em discos externos/opcionais, use `nofail` para o boot não travar quando o device não estiver presente.
- `umount` falha com "target is busy" se algum processo usa o ponto; localize com `fuser -vm /mnt` ou `lsof +D /mnt`, ou use `umount -l` como saída temporária.

## Companheiros
- `findmnt`, `lsblk`, `blkid`, `df` para inspeção (já citados acima).
- `udisksctl mount -b /dev/sdb1` para montar como usuário comum sem editar fstab.
