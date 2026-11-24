# SolOS Aurora 0.4 — laboratório

Kernel próprio experimental para VM x86 com BIOS legado. Sem instalador, rede ou Ghost. Veja a [decisão da nova fase](../docs/solos-aurora.md).

## Testar uma VM descartável

Compile a ISO abaixo. Para usar só RAM, inicialize sem disco, removendo a opção `-drive` do comando. Para habilitar persistência, crie uma **imagem nova** com `scratch.py` (ele recusa sobrescrita) e conecte-a como IDE secundário slave:

```sh
cd aurora
python3 scratch.py aurora-lab.img
qemu-system-x86_64 -machine pc,accel=tcg -m 64 -nodefaults \
  -vga std -nic none -boot d -cdrom build/solos-aurora-0.4.iso \
  -drive file=aurora-lab.img,format=raw,if=ide,index=3,cache=writeback \
  -display none -monitor none -serial stdio
```

**Não** use disco físico, passthrough, pendrive, imagem que contenha dados ou modo de cache que ignore flush. Este caminho de persistência foi testado em QEMU/BIOS, não em VirtualBox nem em hardware.

No serial, use `salvar Meu primeiro documento`, `propor` → `negar`, depois `propor` → `aprovar`. Confirme `DISCO` nas respostas. Encerre o QEMU com Ctrl+C e inicie outra instância com a **mesma** imagem, sem rodar `scratch.py` de novo. Use `documento` e `diario`: devem reaparecer o texto e os dois recibos, sem reabrir a Bancada ou reaplicar decisões. Se o disco não for reconhecido, as mudanças ficam em RAM.

O armazenamento atende a **uma linha de até 40 caracteres ASCII** e aos últimos quatro recibos; não é um sistema de arquivos. O kernel só grava nas duas posições de snapshot do disco marcado, alternando entre elas e pedindo flush antes de confirmar. CRC32 detecta corrupção acidental, mas não autentica nada. Se o snapshot mais novo estiver corrompido, pode-se perder a última versão e voltar à anterior. Propostas pendentes não são restauradas; IDs de propostas que não geraram recibo podem ser reutilizados.

Para ver o Explorer, troque `-display none` por um display gráfico disponível no host. Use 1 (Início), 2 (Arquivos), 3 (Apps), 4 (Diário), Enter, Esc e A/N para decidir. O mouse PS/2 também funciona. A prévia `Boas-vindas.txt` continua embutida; ler e editar o documento persistido é, por enquanto, pelo serial.

## Compilar e verificar no host

Em Linux x86_64: Make, GCC capaz de emitir objetos `-m32` (sem libc de 32 bits), GNU binutils, GRUB Multiboot/BIOS (`grub-common` e `grub-pc-bin` em Ubuntu), xorriso, QEMU x86 e Python 3.

```sh
make -C aurora test         # máquina de estados em host
make -C aurora iso          # aurora/build/solos-aurora-0.4.iso
make -C aurora smoke        # sem disco: boot BIOS, Explorer, serial e mouse PS/2
make -C aurora smoke-vault  # boot frio, recuperação via CRC e disco estranho intacto
make -C aurora run          # sessão interativa serial sem disco
```
