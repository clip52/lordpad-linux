# PE Router Routes Cheatsheet (Automação) — NETCONF/YANG + SNMP

Coleta programática de rotas RIP, Static e Direct Connected, cruzadas com a description da
interface roteada, em Junos MX, Cisco IOS XE, Cisco IOS XR e Huawei/VRP. Foco em NETCONF/YANG
como método principal, com SNMP como complemento (sobretudo pra description de interface, onde
o SNMP é praticamente universal via `ifAlias`).

**RIP é o protocolo prioritário neste ambiente**, então o mapeamento abaixo foi reorganizado com
RIP em primeiro plano em cada vendor, e static/direct como os protocolos secundários que já
estavam bem cobertos na primeira versão deste material.

**Objetivo final do cruzamento rota↔interface↔description**: identificar a qual cliente/serviço
cada subnet roteada por RIP pertence, a partir do identificador de circuito embutido na
description da interface. A extração do identificador em si é feita por regex próprio (fora do
escopo deste material); o papel da automação aqui é garantir que cada rota chegue emparelhada com
a description completa e correta, sem perda, e sinalizar os casos em que esse emparelhamento
falha — rota sem interface resolvida, ou interface sem description cadastrada. Esses casos de
falha são o que mais importa detectar, porque são exatamente o que um levantamento manual costuma
deixar passar.

## Panorama por vendor — RIP em primeiro plano

| Vendor | RIP (rotas aprendidas) | Static | Direct | Interface description |
|---|---|---|---|---|
| Junos MX | `get-route-information` com `protocol="rip"` (RPC nativo) | idem, `protocol="static"` | idem, `protocol="direct"` | `get-interface-information` ou `ifAlias` (SNMP) |
| Cisco IOS XE | **sem modelo YANG nativo confiável para RIB de RIP**; usar IP-FORWARD-MIB via SNMP | modelo nativo IOS XE (parcial) ou SNMP | idem | `ifAlias` (SNMP) é o caminho mais estável |
| Cisco IOS XR | `Cisco-IOS-XR-ip-rip-oper` (existe módulo operacional dedicado) | `Cisco-IOS-XR-ip-static-cfg` / `Cisco-IOS-XR-ip-rib-ipv4-oper` | `Cisco-IOS-XR-ip-rib-ipv4-oper` | `Cisco-IOS-XR-ifmgr-oper` ou `ifAlias` (SNMP) |
| Huawei VRP | **não encontrei módulo `huawei-rip` publicado**; usar IP-FORWARD-MIB via SNMP ou CLI+parsing como fallback | `huawei-staticrt` | `huawei-fib` | `huawei-ifm` ou `ifAlias` (SNMP) |

Dois pontos que mudam a estratégia em relação a uma primeira leitura otimista do assunto:

1. **Cisco IOS XR tem um módulo YANG operacional dedicado para RIP** (`Cisco-IOS-XR-ip-rip-oper`,
   container `routes`/`route` com prefixo, prefix-length e dados da rota), confirmado na base pública
   de modelos YangModels/yang. Esse é o caminho mais sólido dos quatro vendors para RIP via NETCONF.
2. **Não encontrei confirmação pública de um módulo `huawei-rip` dedicado**, nem de suporte
   documentado a RIP via NETCONF nativo em IOS XE. Para esses dois vendors, a rota mais confiável
   hoje é SNMP (IP-FORWARD-MIB, filtrando pelo protocolo de origem da rota) ou CLI com parsing, não
   NETCONF/YANG. Isso não significa que o suporte não exista, é possível que módulos específicos de
   plataforma cubram isso e não tenham aparecido nas fontes que consultei, mas não vou apresentar
   como certeza algo que não confirmei. Vale checar `get-schema` direto no equipamento, ou abrir
   chamado com o fabricante/TAC, antes de descartar NETCONF para RIP nesses dois vendors.

Tenho confiança alta na existência e no propósito geral dos módulos static/direct/RIP-XR listados
acima, mas o path exato de XPath e a disponibilidade por versão de software variam bastante entre
releases. Antes de rodar em produção, valide o schema real do equipamento com `get-schema` (ou
equivalente) na versão específica que você tem no parque.

## Junos MX — via PyEZ (RPC nativo, o caminho mais direto)

```python
# Comentários em português conforme padrão da coleção
from jnpr.junos import Device
from lxml import etree

def coletar_rotas_junos(host, user, password, protocolo, tabela="inet.0"):
    """Coleta rotas de um protocolo específico via RPC nativo.
    protocolo: "rip", "static" ou "direct" -- os três são suportados igualmente
    pelo mesmo RPC get-route-information, sem diferença de tratamento."""
    with Device(host=host, user=user, password=password) as dev:
        # get-route-information é o RPC por trás de "show route"
        resp = dev.rpc.get_route_information(protocol=protocolo, table=tabela)
        rotas = []
        for rt in resp.findall(".//rt"):
            destino = rt.get("junos:style", "")
            prefixo = rt.findtext("rt-destination")
            for entry in rt.findall("rt-entry"):
                next_hop = entry.find(".//nh")
                interface = next_hop.findtext("via") if next_hop is not None else None
                rotas.append({"prefixo": prefixo, "interface": interface, "protocolo": protocolo})
        return rotas

# Uso direcionado a RIP, que é o protocolo prioritário neste ambiente
rotas_rip = coletar_rotas_junos("mx01.pe", "netconf-user", "senha", "rip")

def coletar_descriptions_junos(host, user, password):
    """Cruza description de todas as interfaces (RPC get-interface-information)."""
    with Device(host=host, user=user, password=password) as dev:
        resp = dev.rpc.get_interface_information(descriptions=True)
        descs = {}
        for iface in resp.findall(".//physical-interface"):
            nome = iface.findtext("name").strip()
            desc = iface.findtext("description")
            descs[nome] = desc.strip() if desc is not None else None
        return descs

# Uso
rotas_static = coletar_rotas_junos("mx01.pe", "netconf-user", "senha", "static")
descs = coletar_descriptions_junos("mx01.pe", "netconf-user", "senha")
for r in rotas_static:
    r["description"] = descs.get(r["interface"])
```

## Cisco IOS XE — RIP via SNMP, static via NETCONF (modelo nativo)

Não encontrei um caminho NETCONF/YANG confiável e documentado para ler a RIB de RIP no IOS XE
(o suporte de NETCONF a modelos operacionais de RIP historicamente é fraco nessa plataforma). Para
RIP, a via mais sólida é IP-FORWARD-MIB via SNMP, filtrando pelo campo de protocolo de origem da
rota (`ipCidrRouteProto`, valor `8` = RIP conforme a IANA-RTPROTO enumeration usada nessa MIB).
Static routes têm melhor cobertura no modelo nativo IOS XE.

```python
from ncclient import manager
from pysnmp.hlapi import *

NS_NATIVE = "http://cisco.com/ns/yang/Cisco-IOS-XE-native"

# ipCidrRouteProto: valor 8 = rip, 2 = local (direct), 3 = netmgmt (static) -- conforme IANA-RTPROTO
IP_CIDR_ROUTE_PROTO_RIP = 8
IP_CIDR_ROUTE_PROTO_STATIC = 3
IP_CIDR_ROUTE_PROTO_LOCAL = 2

def coletar_rip_snmp_iosxe(host, community):
    """Coleta rotas RIP via IP-FORWARD-MIB (ipCidrRouteTable), filtrando pelo protocolo.
    Funciona também em IOS XR e VRP, já que é uma MIB padrão IETF, não específica de vendor."""
    rotas = []
    for (errInd, errStat, errIdx, varBinds) in nextCmd(
        SnmpEngine(), CommunityData(community), UdpTransportTarget((host, 161)),
        ContextData(), ObjectType(ObjectIdentity("IP-FORWARD-MIB", "ipCidrRouteProto")),
        lexicographicMode=False
    ):
        if errInd:
            break
        for oid, valor in varBinds:
            if int(valor) == IP_CIDR_ROUTE_PROTO_RIP:
                rotas.append({"oid": str(oid)})  # cruzar com ipCidrRouteIfIndex pra achar a interface
    return rotas

def coletar_static_iosxe(host, user, password):
    """Coleta rotas estáticas via filtro subtree no modelo nativo IOS XE."""
    filtro = f"""
    <native xmlns="{NS_NATIVE}">
      <ip>
        <route/>
      </ip>
    </native>
    """
    with manager.connect(host=host, port=830, username=user, password=password,
                          hostkey_verify=False, device_params={"name": "iosxe"}) as m:
        resp = m.get_config(source="running", filter=("subtree", filtro))
        return resp.data_xml  # parsear com lxml/xmltodict conforme necessidade

def coletar_descriptions_snmp_iosxe(host, community):
    """Para IOS XE, description de interface via SNMP (ifAlias) costuma ser mais estável
    que via NETCONF, cujos paths de description variam bastante entre 16.x e 17.x."""
    from pysnmp.hlapi import (getCmd, SnmpEngine, CommunityData, UdpTransportTarget,
                                ContextData, ObjectType, ObjectIdentity, nextCmd)
    descs = {}
    for (errInd, errStat, errIdx, varBinds) in nextCmd(
        SnmpEngine(), CommunityData(community), UdpTransportTarget((host, 161)),
        ContextData(), ObjectType(ObjectIdentity("IF-MIB", "ifAlias")), lexicographicMode=False
    ):
        if errInd or errStat:
            break
        for varBind in varBinds:
            oid, valor = varBind
            descs[str(oid)] = str(valor)
    return descs
```

## Cisco IOS XR — via ncclient (modelos Cisco-IOS-XR-*, com módulo dedicado a RIP)

Dos quatro vendors, IOS XR é o que tem o caminho NETCONF mais direto pra RIP: existe um módulo
operacional dedicado, `Cisco-IOS-XR-ip-rip-oper`, com um container `routes`/`route` específico
pra RIB de RIP (prefix, prefix-length e dados de rota), confirmado na base pública YangModels/yang.

```python
from ncclient import manager

NS_RIP = "http://cisco.com/ns/yang/Cisco-IOS-XR-ip-rip-oper"
NS_RIB = "http://cisco.com/ns/yang/Cisco-IOS-XR-ip-rib-ipv4-oper"
NS_STATIC = "http://cisco.com/ns/yang/Cisco-IOS-XR-ip-static-cfg"
NS_IFMGR = "http://cisco.com/ns/yang/Cisco-IOS-XR-ifmgr-oper"

def conectar_xr(host, user, password):
    return manager.connect(host=host, port=830, username=user, password=password,
                            hostkey_verify=False, device_params={"name": "iosxr"})

def coletar_rip_xr(host, user, password):
    """RIB de RIP via módulo operacional dedicado Cisco-IOS-XR-ip-rip-oper.
    Este é o caminho mais direto para RIP entre os quatro vendors cobertos aqui."""
    filtro = f'<rip xmlns="{NS_RIP}"/>'
    with conectar_xr(host, user, password) as m:
        resp = m.get(filter=("subtree", filtro))
        return resp.data_xml  # container routes/route: prefix, prefix-length, next-hop, interface

def coletar_rib_xr(host, user, password):
    """RIB operacional (todas as rotas, inclusive direct/connected) via Cisco-IOS-XR-ip-rib-ipv4-oper."""
    filtro = f'<rib xmlns="{NS_RIB}"/>'
    with conectar_xr(host, user, password) as m:
        resp = m.get(filter=("subtree", filtro))
        return resp.data_xml

def coletar_static_cfg_xr(host, user, password):
    """Configuração de static routes (não operacional) via Cisco-IOS-XR-ip-static-cfg."""
    filtro = f'<router-static xmlns="{NS_STATIC}"/>'
    with conectar_xr(host, user, password) as m:
        resp = m.get_config(source="running", filter=("subtree", filtro))
        return resp.data_xml

def coletar_descriptions_xr(host, user, password):
    """Description de interfaces via Cisco-IOS-XR-ifmgr-oper."""
    filtro = f'<interfaces xmlns="{NS_IFMGR}"/>'
    with conectar_xr(host, user, password) as m:
        resp = m.get(filter=("subtree", filtro))
        return resp.data_xml
```

## Huawei / VRP — via ncclient (device_params huaweiyang); RIP sem módulo YANG confirmado

Não encontrei confirmação pública de um módulo `huawei-rip` (nem equivalente) nos repositórios de
modelos YANG da Huawei consultados. Isso não prova ausência (a Huawei tem modelos privados por
plataforma que não circulam publicamente, e o parque específico de vocês pode ter algo que não
apareceu nas fontes que busquei), mas não vou apresentar um nome de módulo como se fosse
confirmado quando não encontrei essa confirmação. Duas rotas concretas para não travar nisso:

1. **Checar localmente**: rode `get-schema` (ou o equivalente do fabricante) direto no equipamento
   e procure por qualquer módulo com "rip" no nome. Se existir na versão de VRP do seu parque, o
   padrão de uso é o mesmo dos outros `huawei-*` abaixo (namespace `urn:huawei:yang:...`).
2. **Fallback confiável**: SNMP via IP-FORWARD-MIB, igual ao usado no IOS XE acima — é MIB padrão
   IETF, então funciona em VRP sem depender de suporte NETCONF a RIP.

```python
from ncclient import manager

def conectar_huawei(host, user, password):
    return manager.connect(host=host, port=830, username=user, password=password,
                            hostkey_verify=False, allow_agent=False, look_for_keys=False,
                            device_params={"name": "huaweiyang"})

def coletar_fib_huawei(host, user, password):
    """FIB/RIB via módulo huawei-fib. Cobre direct e static com boa confiança; para RIP,
    veja a nota acima -- este módulo pode ou não expor rotas RIP dependendo da versão de VRP."""
    filtro = '<fib xmlns="urn:huawei:yang:huawei-fib"/>'
    with conectar_huawei(host, user, password) as m:
        resp = m.get(filter=("subtree", filtro))
        return resp.data_xml

def coletar_static_huawei(host, user, password):
    """Rotas estáticas configuradas via huawei-staticrt."""
    filtro = '<staticrt xmlns="urn:huawei:yang:huawei-staticrt"/>'
    with conectar_huawei(host, user, password) as m:
        resp = m.get_config(source="running", filter=("subtree", filtro))
        return resp.data_xml

def coletar_descriptions_huawei(host, user, password):
    """Description de interfaces via huawei-ifm."""
    filtro = '<ifm xmlns="urn:huawei:yang:huawei-ifm"/>'
    with conectar_huawei(host, user, password) as m:
        resp = m.get(filter=("subtree", filtro))
        return resp.data_xml

def coletar_rip_snmp_huawei(host, community):
    """Fallback via SNMP (IP-FORWARD-MIB) quando não há módulo YANG confirmado para RIP.
    Reaproveita a mesma lógica usada em coletar_rip_snmp_iosxe -- MIB padrão IETF,
    não depende de suporte NETCONF específico da Huawei."""
    return coletar_rip_snmp_iosxe(host, community)  # mesma implementação, MIB é vendor-agnostic
```

## SNMP genérico (fallback multi-vendor para description de interface)

`ifAlias` (OID `1.3.6.1.2.1.31.1.1.1.18`, IF-MIB) é implementado de forma consistente nos quatro
vendors e costuma ser o caminho mais robusto quando o objetivo é só a description, sem precisar
NETCONF liberado no equipamento.

```python
from pysnmp.hlapi import *

def coletar_ifalias_snmp(host, community="public", port=161):
    """Coleta ifIndex -> ifAlias (description) via SNMP walk. Funciona em Junos, IOS XE,
    IOS XR e VRP igualmente, desde que SNMP esteja habilitado."""
    resultado = {}
    for (errInd, errStat, errIdx, varBinds) in nextCmd(
        SnmpEngine(), CommunityData(community), UdpTransportTarget((host, port)),
        ContextData(), ObjectType(ObjectIdentity("1.3.6.1.2.1.31.1.1.1.18")),
        lexicographicMode=False
    ):
        if errInd:
            print(f"Erro SNMP: {errInd}")
            break
        for oid, valor in varBinds:
            if_index = str(oid).split(".")[-1]
            resultado[if_index] = str(valor)
    return resultado
```

## Recipe: consolidar rotas RIP + interface + description em vários PEs

```python
# Esqueleto de orquestração multi-vendor, priorizando RIP. Adapte os parsers específicos
# de cada coletar_* pra normalizar em uma estrutura comum: {prefixo, protocolo, interface, description}

PES = [
    {"host": "mx01.pe", "vendor": "junos", "user": "...", "password": "...", "snmp_community": "..."},
    {"host": "asr01.pe", "vendor": "iosxr", "user": "...", "password": "...", "snmp_community": "..."},
    {"host": "ce01.pe", "vendor": "huawei", "user": "...", "password": "...", "snmp_community": "..."},
    {"host": "csr01.pe", "vendor": "iosxe", "user": "...", "password": "...", "snmp_community": "..."},
]

def coletar_rip_tudo(pe):
    """Coleta RIP + descriptions por vendor, usando o caminho mais confiável
    disponível para cada um (NETCONF nativo onde existe, SNMP como fallback)."""
    if pe["vendor"] == "junos":
        # caminho sólido: RPC nativo cobre RIP diretamente
        rotas = coletar_rotas_junos(pe["host"], pe["user"], pe["password"], "rip")
        descs = coletar_descriptions_junos(pe["host"], pe["user"], pe["password"])
    elif pe["vendor"] == "iosxr":
        # caminho sólido: módulo Cisco-IOS-XR-ip-rip-oper dedicado
        rip_xml = coletar_rip_xr(pe["host"], pe["user"], pe["password"])
        rotas = []  # parsear rip_xml: container routes/route
        descs = coletar_ifalias_snmp(pe["host"], pe.get("snmp_community", "public"))
    elif pe["vendor"] == "huawei":
        # sem módulo YANG confirmado para RIP -- usa fallback SNMP
        rotas = coletar_rip_snmp_huawei(pe["host"], pe.get("snmp_community", "public"))
        descs = coletar_ifalias_snmp(pe["host"], pe.get("snmp_community", "public"))
    elif pe["vendor"] == "iosxe":
        # sem modelo YANG nativo confiável para RIP -- usa fallback SNMP
        rotas = coletar_rip_snmp_iosxe(pe["host"], pe.get("snmp_community", "public"))
        descs = coletar_descriptions_snmp_iosxe(pe["host"], pe.get("snmp_community", "public"))
    else:
        raise ValueError(f"vendor desconhecido: {pe['vendor']}")

    for r in rotas:
        r["description"] = descs.get(r.get("interface"))
        r["pe"] = pe["host"]
    return rotas

resultado_geral = []
for pe in PES:
    resultado_geral.extend(coletar_rip_tudo(pe))
```

## Relatório: subnet → cliente/serviço + detecção de anomalias

O ponto real do cruzamento rota↔interface↔description é identificar a qual cliente/serviço cada
subnet roteada por RIP pertence, usando o identificador de circuito que já vem embutido na
description (extraído por regex próprio, fora do escopo deste material). O papel da coleta aqui é
garantir que cada rota chegue emparelhada com a description completa e correta da interface, sem
perda, e sinalizar os casos em que esse emparelhamento falha, que são exatamente os casos que um
relatório manual deixa passar mais fácil.

```python
def gerar_relatorio(rotas):
    """Recebe a lista consolidada de rotas RIP (já com 'description' preenchida por
    coletar_rip_tudo) e devolve duas listas: relatório normal e anomalias.

    O identificador de circuito/cliente é extraído da description via regex própria do
    usuário -- aqui só passamos a description crua adiante, sem tentar parsear."""
    relatorio = []
    anomalias = []

    for r in rotas:
        linha = {
            "pe": r.get("pe"),
            "prefixo": r.get("prefixo"),
            "interface": r.get("interface"),
            "description": r.get("description"),
        }

        if not r.get("interface"):
            # rota sem interface de saída resolvida (ex.: falha ao cruzar next-hop)
            linha["anomalia"] = "sem_interface"
            anomalias.append(linha)
        elif not r.get("description"):
            # interface existe mas não tem description configurada -- rota "órfã"
            # de identificação de cliente/serviço, provavelmente circuito mal cadastrado
            linha["anomalia"] = "interface_sem_description"
            anomalias.append(linha)
        else:
            relatorio.append(linha)

    return relatorio, anomalias

relatorio, anomalias = gerar_relatorio(resultado_geral)

print(f"{len(relatorio)} rotas RIP com description resolvida")
print(f"{len(anomalias)} anomalias encontradas (sem interface ou sem description)")
for a in anomalias:
    print(f"  [{a['anomalia']}] PE={a['pe']} prefixo={a['prefixo']} interface={a['interface']}")
```

### Exportar para planilha (entregável do "primeiro momento")

```python
import csv

def exportar_csv(relatorio, anomalias, caminho="relatorio_rip.csv"):
    """Gera uma única planilha com todas as rotas RIP, description completa e flag
    de anomalia. O identificador de cliente/serviço é extraído depois, aplicando o
    regex próprio em cima da coluna 'description'."""
    todas = relatorio + anomalias
    with open(caminho, "w", newline="", encoding="utf-8") as f:
        writer = csv.DictWriter(f, fieldnames=["pe", "prefixo", "interface", "description", "anomalia"])
        writer.writeheader()
        for linha in todas:
            linha.setdefault("anomalia", "")
            writer.writerow(linha)

exportar_csv(relatorio, anomalias)
```

### Rumo ao inventário vivo (evolução natural do relatório acima)

Quando o relatório pontual (opções 1 e 4) já estiver validado, a mesma função `coletar_rip_tudo` +
`gerar_relatorio` vira a base de um job periódico: rode em cron/scheduler, grave o resultado em
banco (mesmo que SQLite pra começar) em vez de CSV, e mantenha um histórico por timestamp pra
detectar não só o estado atual mas também *mudanças* (rota nova, rota que sumiu, description que
mudou de circuito). Nada na estrutura acima precisa ser reescrito pra isso, só trocar o destino da
escrita e agendar a execução. Se quiser, no momento de montar essa parte eu ajudo com o desenho do
schema e o agendamento.

## Caveats
- **Cobertura de RIP por vendor não é uniforme.** Junos (RPC nativo) e IOS XR (`Cisco-IOS-XR-ip-rip-oper`) têm caminho NETCONF direto e razoavelmente confiável. IOS XE e Huawei/VRP não têm, até onde consegui confirmar em fontes públicas; para esses dois, o fallback via SNMP (IP-FORWARD-MIB) é o caminho mais realista hoje. Vale abrir chamado com o fabricante ou testar `get-schema` no equipamento real antes de assumir que não existe suporte nativo — a ausência de confirmação pública não é prova de ausência do recurso.
- IP-FORWARD-MIB (`ipCidrRouteTable`) retorna o protocolo de origem via `ipCidrRouteProto`, mas não traz a description da interface nem sempre resolve o next-hop de forma trivial; o cruzamento com `ifAlias`/`ifIndex` exige atenção a como cada vendor popula `ipCidrRouteIfIndex`.
- RIP como protocolo é cada vez mais raro em redes PE modernas, o que faz parte da documentação e dos módulos YANG operacionais tratarem esse protocolo como caso de segunda linha (compilado sem o pacote, ou sem cobertura de teste completa) mesmo quando o módulo existe. Vale confirmar que o pacote/feature de RIP está de fato ativo no equipamento antes de investigar por que uma coleta retorna vazio.
- Tenho confiança moderada nos XPaths e nomes de container exatos dos modelos YANG citados (especialmente `huawei-fib`, `huawei-staticrt` e os modelos IOS XE nativos), porque variam por versão de software e podem ter sido renomeados/reestruturados entre releases. Sempre valide com `get-schema` ou a documentação YANG da versão específica antes de rodar em produção.
- Autenticação NETCONF (usuário dedicado, porta 830, `netconf-yang`/`netconf ssh` habilitado) precisa estar configurada previamente em cada vendor; isso não é coberto aqui e costuma ser bloqueio comum na primeira tentativa.
- Nome de interface não é normalizado entre vendors (`ge-0/0/0.100` vs `GigabitEthernet0/0/0/1` vs `GE0/0/1`); ao cruzar rota↔description entre PEs de vendors diferentes, normalize antes de comparar/agregar.

## Companheiros
- `pe-routes-cli.md` — comandos CLI equivalentes para inspeção manual pontual
- `ssh.md` — para fallback via SSH + parsing quando NETCONF não está disponível
- `python.md` — fundamentos de Python usados nos snippets acima
