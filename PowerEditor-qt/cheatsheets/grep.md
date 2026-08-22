# grep Cheatsheet

> Busca linhas que casam um padrão. Trabalha bem em pipes e com regex; para o
> detalhe de sintaxe de regex em si, veja o cheatsheet de regex.

## Básico
```bash
grep 'padrao' arquivo
grep 'padrao' *.log               # vários arquivos
cmd | grep 'padrao'               # filtrando saída de outro comando
grep 'erro' arquivo --color=auto  # destaca o trecho casado
```

## Flags essenciais
```bash
grep -i 'erro'    arquivo         # ignora maiúsc/minúsc
grep -v 'debug'   arquivo         # inverte: linhas que NÃO casam
grep -n 'erro'    arquivo         # mostra número da linha
grep -c 'erro'    arquivo         # conta linhas que casam
grep -w 'log'     arquivo         # palavra inteira (não casa "login")
grep -x 'exato'   arquivo         # linha inteira tem que casar
grep -o 'http[^ ]*' arquivo       # imprime só o trecho casado, não a linha
```

## Recursivo (buscar em árvore de arquivos)
```bash
grep -r 'TODO' .                  # recursivo a partir do diretório atual
grep -rn 'funcao' src/            # recursivo + número de linha
grep -rl 'API_KEY' .              # só os NOMES dos arquivos que casam
grep -rL 'license' .              # arquivos que NÃO casam
grep -r 'erro' --include='*.py' . # só em arquivos .py
grep -r 'erro' --exclude-dir={.git,node_modules} .
```

## Contexto ao redor do match
```bash
grep -A 3 'erro' arquivo          # 3 linhas depois (After)
grep -B 3 'erro' arquivo          # 3 linhas antes (Before)
grep -C 3 'erro' arquivo          # 3 antes e 3 depois (Context)
```

## Tipos de regex
```bash
grep    'a\+'  arquivo            # BRE: +, ?, {, |, () precisam de escape \
grep -E 'a+'   arquivo            # ERE: metacaracteres sem escape (recomendado)
grep -P '\d{3}-\d{4}' arquivo     # PCRE (só GNU grep): \d, \w, lookaround etc.
grep -F 'a.b.c' arquivo           # fixo: trata o padrão como texto literal
```

## Listagem e modo silencioso (scripts)
```bash
grep -l 'pat' *                   # lista arquivos com pelo menos um match
grep -h 'pat' *                   # suprime o nome do arquivo na saída
grep -H 'pat' arquivo             # força mostrar o nome do arquivo
grep -q 'pat' arquivo && echo achou   # -q: silencioso, só o código de saída
```

## Receitas
```bash
# truque do colchete: encontra o processo sem casar o próprio grep
ps aux | grep '[n]ginx'

# extrair IPs de um log
grep -oE '([0-9]{1,3}\.){3}[0-9]{1,3}' acesso.log | sort -u

# contar ocorrências por arquivo, recursivo
grep -rc 'erro' . | grep -v ':0$'

# linhas que casam A mas não B
grep 'erro' arquivo | grep -v 'timeout'

# multilinhas / vários padrões
grep -E 'erro|falha|fatal' arquivo
grep -f padroes.txt arquivo       # padrões vindos de um arquivo
```

## Caveats
- Sempre coloque o padrão entre aspas simples para o shell não interpretar `*`, `$`, `?` antes do grep.
- `-P` (PCRE) existe no GNU grep, mas pode faltar no macOS/BSD; ali use `-E` ou instale o GNU grep.
- Em BRE (sem `-E`), `+`, `?`, `{`, `|`, `(` são literais a menos que escapados; isso surpreende quem vem de regex de linguagem. Quando em dúvida, use `-E`.
- `grep -r` segue para dentro de tudo; em repositórios grandes, exclua `.git` e diretórios de build para não poluir e perder tempo.

## Companheiros
- `ripgrep` (`rg`): muito mais rápido em árvores, respeita `.gitignore` por padrão e já é recursivo.
- `sed` para substituir e `awk` para processar por colunas; juntos cobrem o que o grep não faz sozinho.
