# ps Cheatsheet

> Referência de aprofundamento do `ps`. O detalhe que mais confunde é que ele
> aceita três sintaxes diferentes; entender isso resolve a maior parte das dúvidas.

## As três sintaxes
```bash
ps aux                # estilo BSD     (flags SEM hífen)
ps -ef                # estilo UNIX    (flags COM hífen)
ps --sort=-%cpu       # estilo GNU     (longas, com --)
```
> `ps aux` e `ps -ef` mostram quase o mesmo, com colunas diferentes:
> `aux` traz `%CPU`, `%MEM` e `START`; `-ef` traz `PPID` (processo pai) e `STIME`.

## Snapshots comuns
```bash
ps aux                # todos os processos, todos os usuários
ps -ef                # idem, formato UNIX
ps -eLf               # inclui threads (uma linha por thread)
ps aux --sort=-%cpu | head    # top consumidores de CPU
ps aux --sort=-%mem | head    # top consumidores de memória
```

## Colunas customizadas (o jeito mais poderoso)
```bash
ps -eo pid,ppid,user,%cpu,%mem,stat,start,comm
ps -eo pid,user,%mem,rss,comm --sort=-rss   # por memória residente real
ps -eo pid,etime,comm                       # há quanto tempo cada um roda
# colunas úteis: pid ppid user %cpu %mem rss vsz stat etime start comm args
```

## Filtrar processos
```bash
ps -p 1234            # por PID
ps -p 1234,5678       # vários PIDs
ps -C nginx           # por nome do comando
ps -u alice           # por usuário (efetivo)
ps -U alice           # por usuário (real)
ps aux | grep '[n]ginx'   # truque do colchete: evita casar o próprio grep
```

## Visão em árvore (pai → filho)
```bash
ps -ejH               # hierarquia indentada
ps axjf               # árvore estilo BSD com ramos
ps -f --forest -C sshd
```

## Threads
```bash
ps -T -p 1234         # threads de um processo
ps -eLf               # threads de todos (coluna LWP = thread ID)
ps -o nlwp -p 1234    # só a contagem de threads
```

## Receitas
```bash
# PID do processo que escuta numa porta (combine com ss)
ss -ltnp | grep :8080

# matar todos de um nome
ps -C node -o pid= | xargs -r kill

# processo mais antigo ainda rodando
ps -eo etimes,pid,comm --sort=-etimes | head

# uso de memória somado por nome
ps -eo comm,rss --no-headers | awk '{a[$1]+=$2} END{for(k in a) print a[k],k}' | sort -rn | head
```

## Companheiros
- `top` / `htop`: monitor interativo ao vivo (htop tem busca, árvore e kill embutidos).
- `pgrep nome` retorna só os PIDs; `pkill nome` mata por nome; `pidof nome` lista PIDs de um binário exato.
- `pstree -p` para a árvore completa de uma vez.
