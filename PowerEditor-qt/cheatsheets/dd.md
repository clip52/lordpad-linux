# dd Cheatsheet

> Copia dados bloco a bloco. Usado para imagens de disco, pendrives bootáveis e
> backup de setores brutos.

> **Perigo:** o `dd` escreve direto no device, sem confirmação e sem rede de
> segurança. Um `of=` errado (ex.: `/dev/sda` em vez de `/dev/sdb`) **destrói o
> disco na hora**. Sempre confirme o alvo com `lsblk` antes de apertar Enter.

## Sintaxe e operandos
```bash
dd if=ENTRADA of=SAIDA bs=TAMANHO [count=N] [conv=...] [status=progress]
# if = input file     of = output file
# bs = tamanho do bloco (afeta MUITO a velocidade; 4M é um bom padrão)
# count = nº de blocos (limita a cópia)
# status=progress = barra de progresso ao vivo
```

## Gravar ISO em pendrive (instalador bootável)
```bash
lsblk                                    # 1) identifique o device (ex.: /dev/sdb)
sudo umount /dev/sdb*                     # 2) desmonte qualquer partição montada
sudo dd if=distro.iso of=/dev/sdb bs=4M status=progress conv=fsync
sync                                      # 3) garante flush antes de remover
```
> Escreva no **device inteiro** (`/dev/sdb`), não numa partição (`/dev/sdb1`).

## Imagem de disco: criar e restaurar
```bash
# backup do disco inteiro para arquivo
sudo dd if=/dev/sda of=disco.img bs=4M status=progress

# restaurar a imagem de volta
sudo dd if=disco.img of=/dev/sda bs=4M status=progress conv=fsync

# clonar um disco direto em outro (mesmo tamanho ou maior)
sudo dd if=/dev/sda of=/dev/sdb bs=64K conv=noerror,sync status=progress
```

## Backup de MBR / setor de boot
```bash
sudo dd if=/dev/sda of=mbr.bin bs=512 count=1     # salva os 512 bytes do MBR
sudo dd if=mbr.bin of=/dev/sda bs=512 count=1     # restaura
```

## Criar arquivo de tamanho fixo
```bash
dd if=/dev/zero of=arquivo.bin bs=1M count=100    # 100 MB zerados
dd if=/dev/urandom of=aleatorio.bin bs=1M count=10
```

## Apagar dados (wipe)
```bash
sudo dd if=/dev/zero    of=/dev/sdX bs=1M status=progress   # zera tudo
sudo dd if=/dev/urandom of=/dev/sdX bs=1M status=progress   # sobrescreve aleatório
```

## Benchmark rápido de escrita
```bash
dd if=/dev/zero of=teste.bin bs=1G count=1 oflag=dsync   # escrita síncrona
rm teste.bin
```

## Acompanhar o progresso
```bash
# moderno: já incluso no comando
... status=progress

# em um dd que já está rodando sem status:
kill -USR1 $(pgrep -x dd)         # faz o dd imprimir o progresso atual
```

## Flags conv/oflag úteis
```bash
conv=fsync          # sincroniza o output ao terminar (recomendado em pendrive)
conv=noerror        # não para em erro de leitura (clonar disco com defeito)
conv=sync           # preenche blocos com erro com zeros (manter alinhamento)
oflag=direct        # I/O direto, ignora cache de página
oflag=dsync         # cada bloco escrito de forma síncrona
```

## Caveats
- Bloco pequeno demais (`bs=512`) deixa a cópia lenta; grande demais pode estourar memória. `4M` cobre quase tudo.
- Sem `status=progress`, o `dd` fica silencioso até terminar; isso é normal, não travamento.
- `dd` copia o disco **inteiro**, inclusive espaço vazio; a imagem resultante tem o tamanho do device, não dos dados. Comprima com `gzip`/`zstd` no pipe se for guardar.

## Alternativas (mais seguras conforme o caso)
- **Copiar arquivos comuns:** use `cp` ou `rsync`, não `dd`.
- **Disco com setores falhando:** `ddrescue` (pacote `gddrescue`) é feito para isso, com mapa de recuperação e novas tentativas.
- **Barra de progresso e velocidade num pipe:** `pv` (`pv distro.iso | sudo dd of=/dev/sdb bs=4M`).
- **Clonagem de partição inteligente (só blocos usados):** `partclone`.
