# du Cheatsheet

> Mede o espaço ocupado por arquivos e diretórios. Para espaço livre do sistema de
> arquivos, o complementar é o `df`.

## Básico
```bash
du arquivo                    # tamanho em blocos (default)
du -h arquivo                 # legível (K, M, G)
du -h dir/                    # cada subdiretório, recursivo
du -ah dir/                   # inclui arquivos individuais
```

## Resumir (o uso mais comum)
```bash
du -sh dir/                   # só o total do diretório
du -sh *                      # total de cada item do nível atual
du -sh .[!.]* *               # inclui ocultos do nível atual
du -ch *                      # totais + linha de soma geral (grand total)
```

## Ver onde o espaço está indo
```bash
du -h --max-depth=1 /var      # tamanho de cada subdir de 1º nível
du -h -d1 /var | sort -h      # idem, ordenado do menor ao maior
du -ah /var | sort -rh | head -20   # os 20 maiores itens da árvore
du -sh /home/* | sort -rh | head    # maiores diretórios de usuário
```

## Filtros e ajustes úteis
```bash
du -sh --exclude='*.log' dir/ # ignora um padrão
du -shx /                     # -x: não cruza para outros sistemas de arquivos
du -sb arquivo                # tamanho exato em bytes
du --apparent-size -sh dir/   # tamanho "aparente", não blocos alocados
du --time -h dir/             # mostra também data de modificação
```

## Receitas
```bash
# diretório que mais cresce sob /, top 10
du -hx -d1 / 2>/dev/null | sort -rh | head

# achar o vilão descendo nível a nível (manual, mas confiável)
du -h -d1 /var | sort -h        # entra no maior...
du -h -d1 /var/lib | sort -h    # ...e repete

# total ocupado por um tipo de arquivo
find . -name '*.mp4' -print0 | du -ch --files0-from=- | tail -1
```

## Caveats
- `du` conta **blocos alocados no disco**, não o tamanho lógico do arquivo; por isso pode divergir do que o `ls -l` mostra (arquivos esparsos e blocos parciais explicam a diferença). Use `--apparent-size` para o tamanho lógico.
- `du` e `df` divergindo bastante no mesmo ponto costuma indicar **arquivos apagados ainda abertos** por um processo: o espaço só volta quando o processo fecha o arquivo (ache com `lsof +L1`).
- Sem permissão de leitura em subdiretórios, `du` os ignora e o total fica subestimado; rode com `sudo` para medir o sistema inteiro.

## Companheiros
- `ncdu`: navegador interativo de uso de disco (ótimo para caçar o que encher o disco).
- `df -hT` para espaço livre por partição; `dust` como alternativa visual ao `du`.
