# RPM Cheatsheet

> Ferramenta de baixo nível para pacotes `.rpm` no Fedora, RHEL e derivados:
> consulta, instala, verifica e checa assinaturas a partir do banco local.

> **rpm x dnf:** o `rpm` **não resolve dependências nem fala com repositórios**.
> Para instalar algo (puxando o que faltar), use `dnf`. Use `rpm` para consultar
> o que já está instalado, descobrir dono de arquivo, verificar integridade e
> inspecionar um `.rpm` solto. Regra prática: instalar = `dnf`; investigar = `rpm`.

## Consultar pacotes instalados
```bash
rpm -qa                       # todos os pacotes instalados
rpm -qa | grep nginx          # filtra
rpm -q nginx                  # está instalado? mostra versão exata
rpm -qi nginx                 # info completa (versão, dono, licença, descrição)
rpm -q --last                 # instalados recentemente, do mais novo
rpm -q --changelog nginx      # histórico de mudanças do pacote
rpm -q --scripts nginx        # scripts de pré/pós-instalação e remoção
```

## Arquivos e quem os possui
```bash
rpm -ql nginx                 # lista os arquivos que o pacote instalou
rpm -qc nginx                 # só os arquivos de configuração
rpm -qd nginx                 # só a documentação
rpm -qf /usr/sbin/nginx       # qual pacote é dono deste arquivo
rpm -qf $(which htop)         # idem, resolvendo o caminho do binário
```

## Dependências e capacidades
```bash
rpm -qR nginx                 # do que o pacote depende (requires)
rpm -q --provides nginx       # o que ele fornece
rpm -q --whatrequires zlib    # quem depende desta capacidade
rpm -q --whatprovides /bin/sh # quem fornece este recurso/arquivo
```

## Inspecionar um .rpm ANTES de instalar (-p)
```bash
rpm -qpi  pacote.rpm          # info do arquivo (ainda não instalado)
rpm -qpl  pacote.rpm          # arquivos que ele instalaria
rpm -qpR  pacote.rpm          # dependências dele
rpm -qp --scripts pacote.rpm  # scripts que rodaria
```

## Instalar, atualizar, remover (baixo nível)
```bash
rpm -ivh  pacote.rpm          # instala (i=install, v=verbose, h=barra de hash)
rpm -Uvh  pacote.rpm          # atualiza, ou instala se não houver versão
rpm -Fvh  pacote.rpm          # "freshen": só atualiza se já estiver instalado
rpm -e    nginx               # remove (erase)
rpm -Uvh --test pacote.rpm    # simula, não altera nada (dry run)
rpm -Uvh --oldpackage pkg.rpm # permite "downgrade" para versão mais antiga
```
> Estes comandos **falham se faltarem dependências** e não as buscam. Use `dnf install ./pacote.rpm` para resolver automaticamente.

## Verificar integridade (-V)
```bash
rpm -V nginx                  # compara o instalado com os metadados do pacote
rpm -Va                       # verifica TODOS os pacotes (demorado)
rpm -Vf /etc/nginx/nginx.conf # verifica o pacote dono deste arquivo
```
Saída: cada atributo alterado vira um caractere (`.` = ok, `?` = não verificável):
```
S  tamanho difere          U  dono (usuário) difere
M  permissões/modo         G  grupo difere
5  checksum difere         T  data de modificação difere
D  número de device        P  capabilities diferem
L  destino do symlink
# o marcador final indica o tipo: c=config  d=doc  g=ghost  l=license  r=readme
# ex.: "S.5....T.  c /etc/nginx/nginx.conf"  => config editada (normal)
```

## Assinaturas e chaves GPG
```bash
rpm --import /etc/pki/rpm-gpg/RPM-GPG-KEY-fedora   # importa chave do repo
rpm -qa gpg-pubkey*           # chaves GPG importadas
rpm -qi gpg-pubkey-XXXX       # detalhe de uma chave
rpm -K pacote.rpm             # checa assinatura/integridade do arquivo
rpm --checksig pacote.rpm     # idem (forma longa)
```

## Banco de dados rpm
```bash
rpm --rebuilddb               # reconstrói o índice (corrupção do banco)
rpm --eval '%{_dbpath}'       # mostra ONDE fica o banco neste sistema
```
> O backend do banco passou de BerkeleyDB para SQLite em versões recentes do
> Fedora, e o caminho migrou para `/usr/lib/sysimage/rpm` em releases mais novas
> (em vez do antigo `/var/lib/rpm`). Tenho confiança média nos releases exatos;
> consulte `rpm --eval '%{_dbpath}'` para o caminho real da sua máquina.

## Extrair o conteúdo sem instalar
```bash
rpm2cpio pacote.rpm | cpio -idmv   # extrai todos os arquivos no diretório atual
rpm2archive pacote.rpm             # gera pacote.rpm.tgz (alternativa moderna)
```

## Formato de query customizado
```bash
rpm -qa --qf '%{NAME} %{VERSION}-%{RELEASE} %{ARCH}\n' | sort
rpm -qa --qf '%{INSTALLTIME:date} %{NAME}\n' | sort   # por data de instalação
rpm -q --qf '%{SIZE}\n' nginx                          # tamanho instalado em bytes
```

## Caveats
- `rpm -e --nodeps pacote` força a remoção ignorando dependências e pode **quebrar outros pacotes**; evite, prefira deixar o `dnf` decidir.
- Instalar `.rpm` com `rpm -i` que tenha dependências resulta em erro de "Failed dependencies"; isso é esperado, troque por `dnf install ./arquivo.rpm`.
- Config marcada com `c` aparecendo em `rpm -V` quase sempre é só edição legítima sua, não corrupção.

## Companheiros
- `dnf` para qualquer instalação/atualização que envolva dependências (já na coleção).
- `dnf repoquery` faz consultas equivalentes ao `rpm -q`, porém **nos repositórios**, não só no instalado.
- `rpmbuild` para empacotar; `rpm2cpio`/`cpio` para extrair, como acima.
