# ls Cheatsheet

> Referência de aprofundamento das flags do `ls`. Para o dia a dia geral, veja o
> cheatsheet de Linux CLI; aqui o foco é cobrir ordenação, formato e metadados a fundo.

## Uso comum
```bash
ls                    # arquivos do diretório atual (não-ocultos)
ls dir/               # de outro diretório
ls -a                 # inclui ocultos (incl. . e ..)
ls -A                 # ocultos, mas sem . e ..
ls -l                 # formato longo (perms, dono, tamanho, data)
ls -lh                # tamanhos legíveis (K, M, G)
ls -la                # longo + ocultos (o combo mais usado)
```

## Formato longo: o que cada coluna significa
```bash
ls -l
# -rw-r--r--  1  alice  staff  4096  May  7 10:30  arquivo.txt
#  │           │  │      │      │     │             └ nome
#  │           │  │      │      │     └ data de modificação
#  │           │  │      │      └ tamanho em bytes
#  │           │  │      └ grupo
#  │           │  └ dono
#  │           └ nº de hard links
#  └ tipo + permissões (- arquivo, d dir, l link, etc.)
```

## Ordenação
```bash
ls -lt                # por data de modificação (mais recente primeiro)
ls -ltr               # idem invertido (mais recente por último, ótimo p/ logs)
ls -lS                # por tamanho (maior primeiro)
ls -lSr               # menor primeiro
ls -lX                # por extensão
ls -lv                # ordem "natural" (file2 antes de file10)
ls --group-directories-first   # diretórios antes dos arquivos
```

## Filtros e formato de saída
```bash
ls -1                 # um por linha (bom para piping)
ls -d */              # só os diretórios do nível atual
ls -F                 # anexa indicador (/ dir, * exec, @ link)
ls -p                 # anexa / só em diretórios
ls --color=auto       # cores por tipo de arquivo
ls -Q                 # nomes entre aspas (revela espaços/caracteres)
ls *.py               # via glob do shell (não é flag do ls)
```

## Recursivo e diretórios
```bash
ls -R                 # recursivo (todo o conteúdo da árvore)
ls -ld dir/           # detalhes do diretório em si, não do conteúdo
ls -lR | less         # navegar árvore grande
```

## Metadados extras
```bash
ls -i                 # mostra o inode
ls -n                 # como -l mas com UID/GID numéricos
ls -lu                # ordena/mostra por último acesso (atime)
ls -lc                # por mudança de status (ctime)
ls --time-style=long-iso -l   # datas em AAAA-MM-DD HH:MM
ls -lZ                # contexto SELinux
```

## Combos do dia a dia
```bash
ls -ltrh              # tudo legível, mais novo embaixo (revisar diretório)
ls -lahS              # ocultos + tamanho legível + maiores primeiro
ls -la --color=auto | grep '^d'   # só linhas de diretório
```

## Caveat
- **Não faça parsing de `ls` em scripts.** Nomes com espaços, quebras de linha ou caracteres especiais quebram o resultado. Para iterar arquivos use globs do shell (`for f in *.txt`) ou `find ... -print0 | xargs -0`. Para tamanho/data de um arquivo, use `stat`.

## Companheiros
- `tree` para visão hierárquica; `stat arquivo` para metadados precisos de um item.
- `eza` (sucessor do `exa`) e `lsd`: substitutos modernos com cores, ícones e árvore embutida (`eza --tree`, `eza -l --git`).
