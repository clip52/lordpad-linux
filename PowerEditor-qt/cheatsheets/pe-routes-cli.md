# PE Router Routes Cheatsheet (CLI) — RIP / Static / Direct Connected + Interface Description

Consultas via CLI para levantar rotas RIP, Static e Direct Connected, e cruzar com a description
da interface roteada em cada uma. Cobre Junos (MX), Cisco IOS XE, Cisco IOS XR e Huawei/VRP.

## Juniper MX (Junos)
```junos
# Rotas por protocolo
show route protocol rip
show route protocol static
show route protocol direct

# Filtrando por tabela de roteamento (VRF)
show route protocol rip table VRF-NAME.inet.0
show route protocol static table VRF-NAME.inet.0

# Saída detalhada com interface de saída
show route protocol rip detail
show route protocol static extensive

# Description da interface
show interfaces ge-0/0/0 descriptions
show interfaces descriptions          # todas de uma vez

# Combinação típica: rota -> next-hop -> interface -> description
show route protocol static table VRF-NAME.inet.0 extensive | match "via|description"
```

## Cisco IOS XE
```cisco
! Rotas por protocolo
show ip route rip
show ip route static
show ip route connected

! Dentro de uma VRF
show ip route vrf VRF-NAME rip
show ip route vrf VRF-NAME static

! Description da interface
show interfaces description
show interfaces GigabitEthernet0/0/1 description

! Ver interface associada a uma rota específica
show ip route 10.0.0.0 255.255.255.0
```

## Cisco IOS XR
```cisco
! Rotas por protocolo (RIB unificado)
show route rip
show route static
show route connected

! Dentro de uma VRF
show route vrf VRF-NAME rip
show route vrf VRF-NAME static

! Description da interface
show interface description
show interface GigabitEthernet0/0/0/1 description

! Detalhe de rota específica com next-hop/interface
show route 10.0.0.0/24 detail
```

## Huawei / VRP (Conware)
```vrp
# Rotas por protocolo
display ip routing-table protocol rip
display ip routing-table protocol static
display ip routing-table protocol direct

# Dentro de uma VPN-instance (VRF)
display ip routing-table vpn-instance VRF-NAME protocol rip
display ip routing-table vpn-instance VRF-NAME protocol static

# Description da interface
display interface description
display interface GigabitEthernet0/0/1 description

# Rota específica com detalhe de interface de saída
display ip routing-table 10.0.0.0 24 verbose
```

## Recipe: cruzar rota → interface → description (manual, um PE por vez)

1. Liste as rotas do protocolo de interesse (`show route protocol static`, `display ip routing-table protocol static`, etc.) e anote a interface de saída de cada rota.
2. Rode o comando de description de interfaces (`show interfaces descriptions`, `display interface description`) uma vez só, retendo tudo.
3. Cruze pela coluna de nome de interface. Em Junos e IOS XE isso costuma bater direto (`ge-0/0/0.100` ↔ `ge-0/0/0.100`); em XR e VRP preste atenção a normalização de nome (abreviações tipo `Gi0/0/0/1` vs `GigabitEthernet0/0/0/1`).

Isso funciona bem para inspeção pontual em um único roteador. Para consolidar isso em vários PEs de uma vez (o cenário mais comum em operação), veja o script de automação: `pe-routes-automation.md` / `pe_routes_collector.py`.

## Caveats
- Nomenclatura de VRF varia: Junos e IOS XR chamam de "routing-instance"/"VRF" de forma mais direta; Huawei usa "vpn-instance" como termo oficial na CLI, mesmo quando o conceito é idêntico a uma VRF MPLS L3VPN.
- Em Junos, `show route protocol direct` normalmente não aparece separado do subconjunto de "local" nas versões mais recentes; tenho confiança moderada de que isso pode variar por versão de Junos, vale conferir com `show route protocol direct table inet.0` no equipamento específico.
- Em IOS XR, `show route` sem VRF mostra a tabela default (global); para VRFs de cliente é obrigatório o `vrf VRF-NAME`.
- Abreviação de nome de interface difere muito entre XR (`Gi`, `Te`, `Hu`) e VRP (`GE`, `XGE`, `100GE`); ao automatizar o cruzamento rota↔description, normalize os nomes antes de comparar.

## Companheiros
- `pe-routes-automation.md` — coleta programática (NETCONF/YANG + SNMP) das mesmas informações em lote
- `ssh.md` — para automatizar via SSH quando NETCONF não está disponível no equipamento
- `bash.md` — para scripts de wrapper em torno das coletas
