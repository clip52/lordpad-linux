# firewalld Cheatsheet — zonas rede-interna e FedoraWorkstation

> Adicionar/remover regras por serviço, porta, protocolo e origem nas duas zonas
> deste notebook. Vale para o firewalld 2.x do Fedora. Tudo aqui precisa de `sudo`.

## Como as duas zonas funcionam aqui
| Zona | Quem cai nela | Política |
|---|---|---|
| `rede-interna` | **origem** `192.168.100.0/24` (IPv4) e `fe80::/10` (IPv6 link-local) | confiável: serviços + TCP/UDP 1024-65535 + DHCP (68/udp do roteador .1, rich rule) |
| `FedoraWorkstation` (padrão) | **interfaces** `enp2s0`, `wlp3s0`: todo o resto | restrita: só `dhcpv6-client` + SSH de 2 IPs (rich rules) |
| `trusted` | **interfaces** `waydroid0`, `podman0`, `veth0` | aceita tudo (containers e Waydroid locais) |

- Zona por **origem** vence zona por **interface**: um pacote da LAN cai na
  `rede-interna` mesmo chegando pela `wlp3s0`.
- Entrada: o que não está liberado é **rejeitado**. Saída: tudo liberado.
- Respostas de conexões que você abriu e ICMP (ping) sempre passam.

## Mapa: o que é padrão x o que é seu
`firewall-cmd --get-zones` lista 16 zonas e `--get-policies` 9 policies, mas quase
tudo vem de pacote e **não se apaga** (voltaria no próximo update):

| Onde | O que é |
|---|---|
| `/usr/lib/firewalld/zones/` | zonas de fábrica (block, dmz, drop, external, home, internal, public, work, FedoraServer, FedoraWorkstation, trusted, nm-shared, P2P-WiFi-Display) + `libvirt*` do GNOME Boxes/virt-manager |
| `/usr/lib/firewalld/policies/` | `gateway-*` (desativadas), `libvirt-*`, `allow-host-ipv6` (ICMPv6 básico) |
| **`/etc/firewalld/zones/`** | **só o que é seu**: `FedoraWorkstation.xml`, `rede-interna.xml`, `trusted.xml` |

- Um arquivo em `/etc` com o mesmo nome de um em `/usr/lib` **sobrescreve** a zona de fábrica.
  Apagar o de `/etc` + `--reload` = volta ao padrão.
- Zona sem interface nem origem ligada **não faz nada**; só importam as de `--get-active-zones`.
- `libvirt` (`virbr0`) aparece ativa quando a rede `default` do libvirt está de pé (GNOME Boxes/virt-manager); é gerenciada pelo libvirt, não mexer.
- `*.xml.old` é o backup automático que o firewalld grava a cada mudança permanente; pode apagar.

```bash
ls /etc/firewalld/zones/ /etc/firewalld/policies/     # o que foi customizado
diff /usr/lib/firewalld/zones/public.xml /etc/firewalld/zones/public.xml
firewall-cmd --permanent --load-zone-defaults=public   # zona de fábrica → padrão
```

## Runtime x permanente (a regra de ouro)
```bash
firewall-cmd --zone=Z --add-...               # só runtime: some no reload/boot
firewall-cmd --permanent --zone=Z --add-...   # só disco: vale após --reload
firewall-cmd --reload                         # aplica o permanente
firewall-cmd --runtime-to-permanent           # salva o runtime atual no disco
```
Padrão seguro: testar em runtime → se funcionou, `--runtime-to-permanent`.
Para regra temporária: `--timeout=30m` (só runtime).

## Consultar
```bash
firewall-cmd --get-active-zones               # zonas em uso e o que liga cada uma
firewall-cmd --get-default-zone
firewall-cmd --zone=rede-interna --list-all
firewall-cmd --permanent --zone=rede-interna --list-all   # o que está no disco
firewall-cmd --get-zone-of-interface=wlp3s0
firewall-cmd --get-zone-of-source=192.168.100.0/24
firewall-cmd --get-services                   # serviços predefinidos
firewall-cmd --info-service=samba-client      # portas que um serviço abre
firewall-cmd --zone=rede-interna --query-port=8123/tcp    # yes / no
```

## Serviços (preferir a portas soltas)
```bash
firewall-cmd --permanent --zone=rede-interna --add-service=ssh
firewall-cmd --permanent --zone=rede-interna --remove-service=cockpit
firewall-cmd --permanent --zone=FedoraWorkstation --add-service=ssh
firewall-cmd --permanent --zone=FedoraWorkstation --remove-service=ssh
firewall-cmd --reload
```

## Portas (única ou faixa, TCP ou UDP)
```bash
firewall-cmd --permanent --zone=rede-interna --add-port=443/tcp
firewall-cmd --permanent --zone=rede-interna --add-port=60000-61000/udp
firewall-cmd --permanent --zone=rede-interna --remove-port=1024-65535/tcp
firewall-cmd --permanent --zone=FedoraWorkstation --add-port=8123/tcp
firewall-cmd --reload
```
Remover exige o texto **idêntico** ao adicionado (`1024-65535/tcp` não remove `8080/tcp`).

## Protocolos (IP inteiro, não porta)
```bash
firewall-cmd --permanent --zone=rede-interna --add-protocol=gre      # ex.: PPTP
firewall-cmd --permanent --zone=rede-interna --add-protocol=igmp
firewall-cmd --permanent --zone=rede-interna --remove-protocol=gre
```

## Origens (quem é "rede-interna")
```bash
firewall-cmd --permanent --zone=rede-interna --add-source=192.168.100.0/24
firewall-cmd --permanent --zone=rede-interna --add-source=fe80::/10
firewall-cmd --permanent --zone=rede-interna --add-source=192.168.100.54     # host único
firewall-cmd --permanent --zone=rede-interna --remove-source=fe80::/10
```
Se a Algar ativar IPv6 global, adicionar o prefixo `/64` da LAN aqui
(ver com `ip -6 addr show scope global`).

## Interfaces (zona padrão fora de casa)
```bash
firewall-cmd --permanent --zone=FedoraWorkstation --change-interface=wlp3s0
firewall-cmd --set-default-zone=FedoraWorkstation
```
No Fedora o NetworkManager também guarda a zona por conexão:
`nmcli con mod "<conexão>" connection.zone FedoraWorkstation`.

## Rich rules (regra fina: origem + porta, log, limite)
> Não use `--add-source` + `--add-service=ssh` na `FedoraWorkstation` para "liberar só um IP":
> a zona também vale para as interfaces, então o serviço abre para **todo mundo**.
> Para SSH de fora só de IPs específicos, use rich rule (é o que está aplicado hoje,
> para 173.249.63.38 e 163.176.41.53).
```bash
# SSH só de um IP, mesmo na zona restrita
firewall-cmd --permanent --zone=FedoraWorkstation \
  --add-rich-rule='rule family="ipv4" source address="203.0.113.10" service name="ssh" accept'
# bloquear um host da LAN numa porta
firewall-cmd --permanent --zone=rede-interna \
  --add-rich-rule='rule family="ipv4" source address="192.168.100.21" port port="8123" protocol="tcp" reject'
# listar / remover (texto idêntico)
firewall-cmd --zone=rede-interna --list-rich-rules
firewall-cmd --permanent --zone=rede-interna --remove-rich-rule='rule ...'
```

## Serviço próprio (agrupa portas com nome)
```bash
firewall-cmd --permanent --new-service=homeassistant
firewall-cmd --permanent --service=homeassistant --add-port=8123/tcp
firewall-cmd --permanent --service=homeassistant --set-description="Home Assistant"
firewall-cmd --reload
firewall-cmd --permanent --zone=rede-interna --add-service=homeassistant
```
Arquivo gerado: `/etc/firewalld/services/homeassistant.xml`.

## Logs de bloqueio
```bash
firewall-cmd --get-log-denied                 # all / unicast / broadcast / multicast / off
firewall-cmd --set-log-denied=unicast         # corta o spam de multicast (mDNS etc.)
journalctl -k -g 'filter_IN_' --since today   # ver bloqueios
journalctl --rotate && journalctl --vacuum-time=1s   # apaga o journal arquivado (TUDO)
```

## Emergência
```bash
firewall-cmd --panic-on         # derruba TODO tráfego (inclusive o seu)
firewall-cmd --panic-off
firewall-cmd --check-config     # valida os XML antes do reload
~/rollback-firewall-2026-09-23/restaurar.sh           # zonas de antes da reorganização
~/rollback-firewall-2026-09-23-limpeza/restaurar.sh   # zonas de antes da limpeza geral
```
Arquivos das zonas: `/etc/firewalld/zones/<zona>.xml` (o `.xml.old` é o backup automático).
