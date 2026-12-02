# SolOS Aurora 0.6 — laboratório

Kernel próprio experimental para VM x86 com BIOS legado. Sem instalador, rede ou Ghost. Veja a [decisão da nova fase](../docs/solos-aurora.md).

## Testar uma VM descartável

Compile a ISO abaixo. Para usar só RAM, inicialize sem disco, removendo a opção `-drive` do comando. Para habilitar persistência, crie uma **imagem nova** com `scratch.py` (ele recusa sobrescrita) e conecte-a como IDE secundário slave:

```sh
cd aurora
python3 scratch.py aurora-lab.img
qemu-system-x86_64 -machine pc,accel=tcg -m 64 -nodefaults \
  -vga std -nic none -boot d -cdrom build/solos-aurora-0.6.iso \
  -drive file=aurora-lab.img,format=raw,if=ide,index=3,cache=writeback \
  -display none -monitor none -serial stdio
```

**Não** use disco físico, passthrough, pendrive, imagem que contenha dados ou modo de cache que ignore flush. Este caminho de persistência foi testado em QEMU/BIOS, não em VirtualBox nem em hardware.

No serial, use `salvar Meu primeiro documento`, `propor` → `negar`, depois `propor` → `aprovar`. Confirme `DISCO` nas respostas. Encerre o QEMU com Ctrl+C e inicie outra instância com a **mesma** imagem, sem rodar `scratch.py` de novo. Use `documento` e `diario`: devem reaparecer o texto e os dois recibos, sem reabrir a Bancada ou reaplicar decisões. Se o disco não for reconhecido, as mudanças ficam em RAM.

O armazenamento atende a **uma linha de até 40 caracteres ASCII** e aos últimos quatro recibos; não é um sistema de arquivos. O kernel só grava nas duas posições de snapshot do disco marcado, alternando entre elas e pedindo flush antes de confirmar. CRC32 detecta corrupção acidental, mas não autentica nada. Se o snapshot mais novo estiver corrompido, pode-se perder a última versão e voltar à anterior. Propostas pendentes não são restauradas; IDs de propostas que não geraram recibo podem ser reutilizados.

Para usar o Explorer, troque `-display none` por um display gráfico disponível no host. Vá a **Arquivos → Documentos → Meu documento → Editar**. Pelo teclado: `2`, `Enter`, `D`, `Enter`. Digite em layout US (Shift funciona; sem acentos), use Backspace para apagar do fim, Enter para salvar ou Esc para descartar o rascunho. Também dá para clicar nos botões. Apagar toda a linha e salvar deixa o documento vazio. O painel sinaliza **Em DISCO** após um salvamento confirmado, ou **Em RAM** quando o texto não foi persistido.

Desligue a VM, reinicie com a mesma imagem e abra **Meu documento** de novo. Serial e Explorer usam o mesmo documento. Se `salvar` no serial mudar o documento durante a edição no Explorer, Enter ou clique em Salvar **bloqueiam o rascunho antigo** e exibem conflito, sem sobrescrever a versão recente. Enter em conflito reabre a versão atual; Esc descarta o rascunho. A detecção por revisão vale nesta sessão; não há fusão automática de versões. A prévia `Boas-vindas.txt` continua embutida e somente leitura. Use `3` para Apps, `4` para o Diário e `A`/`N` para decidir na Bancada.

## Bancada em modo usuário

Em **Apps → Abrir Bancada**, negar não executa o app. Aprovar entra no módulo separado `workbench.bin`, carregado pelo GRUB. O kernel só mostra **Bancada aberta** se o app retornar normalmente e o kernel reler o estado publicado. A tela e o Diário continuam no Explorer, não no app. Se o módulo falhar, faltar ou sair sem publicar estado, o recibo registra uma abertura não verificada.

É um laboratório para o módulo empacotado: execução síncrona, sem escalonador, timeout, instalador de apps ou suporte a código de terceiros. Não é uma sandbox para código não confiável.

## Compilar e verificar no host

Em Linux x86_64: Make, GCC capaz de emitir objetos `-m32` (sem libc de 32 bits), GNU binutils, GRUB Multiboot/BIOS (`grub-common` e `grub-pc-bin` em Ubuntu), xorriso, QEMU x86 e Python 3.

```sh
make -C aurora test         # máquina de estados em host
make -C aurora iso          # aurora/build/solos-aurora-0.6.iso
make -C aurora smoke        # sem disco: boot BIOS, Explorer, serial e mouse PS/2
make -C aurora smoke-vault   # boot frio, recuperação via CRC e disco estranho intacto
make -C aurora smoke-editor  # edita via PS/2 e compara a tela após desligar e religar
make -C aurora smoke-conflict  # rejeita rascunho antigo por teclado/mouse e confirma disco após reboot
make -C aurora smoke-user    # exceção após publicar, saída sem estado, módulo ausente
make -C aurora run          # sessão interativa serial sem disco
```

## Bancada em Sol (experimental)

A ISO alternativa `make iso-sol` usa o primeiro módulo compilado em Sol.
Veja o [contrato da Bancada e os testes](sol/README.md). O build padrão segue em Assembly.
