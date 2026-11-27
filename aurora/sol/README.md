# Sol — primeiro módulo da Bancada

Corte experimental. Uma função `main` retorna um literal `u32` decimal ou
hexadecimal; o compilador em Python emite LLVM IR freestanding. A Bancada
publica `0x4e45504f` (`OPEN` em little-endian). Não há I/O, runtime,
variáveis, expressões, alocação ou garantias gerais de memória nesta etapa.

```sol
fn main() -> u32 {
    return 0x4e45504f;
}
```

## Contrato do Aurora 0.6

- O kernel atual é **x86 de 32 bits (i386)**, mesmo com `qemu-system-x86_64`
  como emulador. x86-64 nativo fica para outra etapa.
- GRUB entrega um único módulo binário sem cabeçalho, com 1 a 4096 bytes;
  a primeira instrução fica no byte zero. O kernel copia o módulo para uma
  página de código e o executa em modo usuário com uma página de pilha e
  uma caixa postal gravável de uma página, ambas zeradas a cada execução.
- `EAX` aponta para a caixa postal na entrada, com o topo da pilha alinhado
  em 16 bytes. O adaptador `entry.S` chama `sol_main` pela convenção de chamada
  i386, grava o `u32` retornado no offset zero e sai com `int 0x80`.
  A chamada entre o adaptador e Sol é relativa; o binário é carregável sem
  endereço fixo nem relocação em tempo de execução.
- O kernel só executa a ação após aprovação. A saída normal sozinha não basta:
  o kernel verifica o estado publicado antes de emitir o recibo. Exceção conta
  como falha mesmo que a caixa postal tenha sido preenchida. O módulo é o
  empacotado na ISO; ainda não há API geral de apps, acesso a arquivos ou timeout.

## Compilar e testar

Dentro de `aurora/`, em Linux com Python 3, LLVM (`llc`), assembler/linker
para i386, GRUB BIOS, xorriso e QEMU:

```sh
make test-sol
make iso-sol
make smoke-sol
make smoke-user
```

`iso-sol` gera `build/solos-aurora-0.6-sol.iso`. `make iso` mantém a Bancada
em Assembly. `smoke-sol` usa o fluxo real do Explorer para negar e aprovar
na ISO alternativa; `smoke-user` conserva os módulos de controle em Assembly
(exceção depois de publicar, saída sem publicação e módulo ausente).

O front-end usa apenas a biblioteca padrão do Python e escreve o IR com
terminadores LF. O build em Windows e a equivalência entre hosts ainda não
foram validados. O primeiro build local usou libLLVM 21 para gerar o objeto
porque o executável `llc` não estava instalado; `LLC` é configurável no Makefile.
