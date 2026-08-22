# find Cheatsheet

> Busca recursiva por arquivos e diretórios, com filtros encadeáveis e capacidade
> de executar ações sobre o que encontra.

## Forma geral
```bash
find [onde] [filtros] [ação]
find . -name '*.log'              # padrão: ação implícita é -print
find /var/log -type f -name '*.gz'
```

## Por nome
```bash
find . -name '*.txt'              # case-sensitive (aspas evitam o shell expandir)
find . -iname '*.TXT'             # ignora maiúsc/minúsc
find . -name 'foo*' -not -name '*.bak'
find . -path '*/cache/*'          # casa o caminho inteiro, não só o nome
find . -regex '.*/[0-9]+\.log'    # caminho casando regex
```

## Por tipo
```bash
find . -type f                    # arquivos
find . -type d                    # diretórios
find . -type l                    # links simbólicos
find . -type d -empty             # diretórios vazios
find . -type f -empty             # arquivos vazios
```

## Por tempo
```bash
find . -mtime -7                  # modificado nos últimos 7 dias
find . -mtime +30                 # modificado há mais de 30 dias
find . -mmin -60                  # modificado na última hora
find . -newer referencia.txt      # mais novo que este arquivo
find . -atime +90                 # acessado há mais de 90 dias
```

## Por tamanho
```bash
find . -size +100M                # maior que 100 MB
find . -size -1k                  # menor que 1 KB
find . -size +1G -type f          # arquivos grandes
```

## Por permissão e dono
```bash
find . -perm -u+x                 # com bit de execução do dono
find . -perm 0777                 # exatamente 777 (perigoso achar isso)
find . -user alice
find . -group www-data
find . -nouser                    # dono não existe mais (UID órfão)
```

## Controlar profundidade
```bash
find . -maxdepth 1 -type f        # só o nível atual, não recursa
find . -mindepth 2                # ignora o nível atual
```

## Pular diretórios (-prune)
```bash
find . -path './node_modules' -prune -o -name '*.js' -print
find . -type d -name .git -prune -o -type f -print   # ignora .git
```

## Executar ações
```bash
find . -name '*.tmp' -delete                  # apaga (cuidado!)
find . -name '*.sh' -exec chmod +x {} \;      # um processo por arquivo
find . -name '*.log' -exec rm {} +            # agrupa em poucas chamadas (mais rápido)
find . -name '*.conf' -execdir cp {} {}.bak \; # executa no diretório do arquivo
find . -name '*.bak' -ok rm {} \;             # pede confirmação a cada um
find . -type f -print0 | xargs -0 grep 'erro' # seguro com nomes com espaço
```

## Combinar condições
```bash
find . -name '*.jpg' -o -name '*.png'         # OU
find . -type f -a -size +1M                    # E (-a é o padrão entre filtros)
find . -type f ! -name '*.txt'                 # negação
find . \( -name '*.tmp' -o -name '*.bak' \) -delete   # agrupar com \( \)
```

## Receitas
```bash
# 10 maiores arquivos da árvore
find . -type f -printf '%s\t%p\n' | sort -rn | head

# limpar logs antigos com segurança
find /var/log -type f -name '*.log' -mtime +30 -delete

# links simbólicos quebrados
find . -xtype l

# arquivos modificados hoje
find . -type f -daystart -mtime 0

# corrigir permissões: dirs 755, arquivos 644
find . -type d -exec chmod 755 {} +
find . -type f -exec chmod 644 {} +
```

## Caveats
- `-name` casa **só o nome base**, não o caminho; para casar caminho use `-path` ou `-regex`.
- A ordem importa: filtros são avaliados da esquerda para a direita; ponha `-prune` antes do que ele deve excluir.
- `-delete` não pergunta nada e é irreversível; rode antes só com `-print` para conferir o que seria apagado.
- Prefira `-exec ... +` ou `-print0 | xargs -0` a `-exec ... \;` por performance e por suportar nomes com espaço.

## Companheiros
- `fd` (`fd-find`): alternativa moderna, mais rápida e com sintaxe simples (`fd '\.log$'`).
- `locate` / `plocate` para busca instantânea por nome via índice (precisa `updatedb`).
- `xargs`, `grep`, `stat` como complementos naturais no pipe.
