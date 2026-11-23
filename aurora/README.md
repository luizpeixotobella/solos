# SolOS Aurora 0.3 — laboratório

Kernel próprio experimental para VM x86 com BIOS legado. Sem instalador, rede, disco gravável ou Ghost conectado. Veja a [decisão da nova fase](../docs/solos-aurora.md).

## Testar a ISO em VM

Crie uma **VM nova**, BIOS/Legacy (desative EFI), 64–128 MiB, VGA compatível, sem disco e sem rede. Monte `solos-aurora-0.3.iso` no leitor óptico e inicie pelo DVD. Em QEMU, use o comando abaixo; no VirtualBox, adapte as mesmas opções (VirtualBox ainda não verificado). No Explorer gráfico, use 1 (Início), 2 (Arquivos) e 3 (Apps); Enter abre, Esc volta, A aprova e N nega. O mouse PS/2 também funciona: clique em Apps → Abrir Bancada, decida e abra o Diário pelo botão ou com 4. O Diário mantém os quatro últimos resultados apenas em RAM. Não grave em USB nem tente instalar no notebook.

```sh
qemu-system-x86_64 -machine pc,accel=tcg -m 64 -nodefaults \
  -vga std -nic none -boot d -cdrom solos-aurora-0.3.iso \
  -display none -monitor none -serial stdio
```

Na VM, tente `propor` → `negar` → `estado` (zero aberturas); depois `propor` → `aprovar` → `recibo`. A Bancada deve aparecer e o recibo deve mostrar `resolved` e `app.state.read=open`. Um novo `aprovar` sem proposta deve ser recusado. `ajuda` lista os comandos. Os recibos não sobrevivem ao reboot. Para encerrar, desligue a VM pelo hipervisor. Na versão acima (serial), pode-se encerrar QEMU com Ctrl+C.

## Compilar e verificar no host

Em Linux x86_64: Make, GCC capaz de emitir objetos `-m32` (sem libc de 32 bits), GNU binutils, GRUB Multiboot/BIOS (`grub-common` e `grub-pc-bin` em Ubuntu), xorriso, QEMU x86 e Python 3.

```sh
make -C aurora test      # máquina de estados em host
make -C aurora iso       # aurora/build/solos-aurora-0.3.iso
make -C aurora smoke     # boot real BIOS, serial e PS/2 via QMP
make -C aurora run       # sessão interativa serial
```

O smoke inicia um PC emulado sem NIC, sem discos graváveis e com servidor QMP por socket Unix temporário privado. Para uma captura VGA, rode `python3 aurora/smoke.py qemu-system-x86_64 aurora/build/solos-aurora-0.3.iso --screenshot aurora/build/aurora.ppm`.
