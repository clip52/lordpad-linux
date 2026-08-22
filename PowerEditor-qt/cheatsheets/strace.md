# strace Cheatsheet

## Uso básico
```bash
strace comando arg1 arg2          # traça um comando novo
strace -p 1234                    # anexa a processo já rodando (PID)
strace -o saida.txt comando       # grava trace em arquivo (não polui stdout do comando)
strace -f comando                 # segue processos filhos/threads criados
strace -ff -o saida comando       # com -f, grava um arquivo por PID (saida.PID)
```

## Filtrar por syscall
```bash
strace -e trace=open,read,write comando     # só essas syscalls
strace -e trace=network comando             # grupo: socket, connect, bind, etc.
strace -e trace=file comando                # grupo: open, stat, chmod, etc.
strace -e trace=process comando             # grupo: fork, exec, wait, etc.
strace -e trace=signal comando              # grupo: sinais
strace -e trace=memory comando              # grupo: mmap, brk, etc.
strace -e trace=%stat comando               # todas as variantes de stat()
strace -e trace=!close comando              # tudo, exceto close
```

## Filtrar por status/erro
```bash
strace -e trace=open -e status=failed comando   # só chamadas que falharam
strace -z comando                               # atalho pra status=successful (inverso)
```

## Anexar / desanexar
```bash
strace -p 1234                    # anexa e segue até Ctrl+C (desanexa sem matar)
strace -p 1234 -p 5678            # múltiplos PIDs simultâneos
strace -p "$(pgrep nome)"         # anexa a todos os processos que casam o nome
```

## Timing e performance
```bash
strace -c comando                 # resumo: tempo, chamadas, erros por syscall
strace -T comando                 # tempo gasto em cada syscall individual
strace -tt comando                # timestamp com microsegundos em cada linha
strace -r comando                 # tempo relativo entre chamadas consecutivas
strace -c -S time comando         # resumo ordenado por tempo (padrão)
strace -c -S calls comando        # resumo ordenado por número de chamadas
```

## Strings, buffers e verbosidade
```bash
strace -s 200 comando             # imprime até 200 chars de strings (padrão: 32)
strace -v comando                 # verbose: não abrevia envs, structs, etc.
strace -x comando                 # strings não-ASCII em hex
strace -xx comando                # todas as strings em hex
strace -e read=3 comando          # dump completo do conteúdo lido no fd 3
strace -e write=1 comando         # dump completo do conteúdo escrito no fd 1
```

## Arquivos e descritores
```bash
strace -e trace=openat comando           # arquivos abertos (glibc moderna usa openat)
strace -e trace=open,openat comando      # cobre ambas variantes
strace -y comando                        # mostra path associado a cada fd
strace -yy comando                       # + detalhes de socket (proto, endereços)
```

## Sinais
```bash
strace comando                    # sinais recebidos aparecem por padrão no trace
strace -e signal=none comando     # suprime exibição de sinais
strace -e trace=signal comando    # só sinais, sem outras syscalls
```

## Filhos, threads e daemons
```bash
strace -f comando                 # segue fork/clone (processos filhos)
strace -ff comando                # + arquivo de saída separado por PID
strace -b execve comando          # desanexa automaticamente no execve (útil c/ -f)
```

## Recipes úteis
```bash
# Por que o programa está "travado"? veja a última syscall bloqueante
strace -p 1234

# Qual arquivo de config ele está tentando ler e não acha
strace -f -e trace=openat comando 2>&1 | grep ENOENT

# Diagnosticar lentidão: top syscalls por tempo total
strace -c -f comando

# Ver todo tráfego de rede (conexões, dados enviados/recebidos)
strace -f -e trace=network -yy comando

# Debug de processo já em produção sem matar o processo
strace -p "$(pgrep -f nome-do-processo)" -o /tmp/trace.log

# Ver argumentos completos de execve (útil pra ver como um wrapper invoca outro binário)
strace -f -e trace=execve -v comando

# Achar por que um script trava esperando arquivo/lock
strace -f -e trace=file,desc comando
```

## Ler a saída
```
open("/etc/passwd", O_RDONLY) = 3          -- syscall(args) = retorno
open("/x", O_RDONLY) = -1 ENOENT (No such file or directory)
                                            -- retorno -1 = erro; ENOENT = motivo
+++ exited with 0 +++                      -- processo terminou, código de saída
--- SIGCHLD {si_signo=SIGCHLD, ...} ---     -- sinal recebido
```

## Companheiros
- `ltrace` — mesma ideia, mas traça chamadas de biblioteca (libc) em vez de syscalls
- `perf trace` — alternativa mais moderna e com menor overhead (usa eBPF/tracepoints)
- `dtrace`/`bpftrace` — tracing dinâmico mais amplo, não limitado a syscalls
- `lsof` — visão estática de arquivos/sockets abertos (sem tracing em tempo real)
- `gdb` — para inspecionar estado interno do processo, não só a fronteira com o kernel

## Caveats
- Overhead é real: `strace` pode deixar o processo consideravelmente mais lento, principalmente com `-f` em processos multi-thread. Evite em produção sob carga alta sem necessidade.
- Por padrão, `strace` precisa de permissão de ptrace sobre o processo-alvo (mesmo usuário, ou root). Kernels com `yama.ptrace_scope` restritivo podem bloquear anexação mesmo como root em alguns casos.
- <cite index="15-1">Para anexar a processos de outros usuários é preciso rodar como root ou ajustar `/proc/sys/kernel/yama/ptrace_scope`.</cite>
