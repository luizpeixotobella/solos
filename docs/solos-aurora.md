# SolOS Aurora — 2026-11-22

**Estado:** laboratório 0.6 em VM, não substitui o SolOS Linux nem é instalador.
**Base:** derivado do trabalho Explorer/Ghost/Ubuntu 26.04 em `bd7d290`.

## O problema que escolhemos resolver

Quem usa um assistente no sistema precisa distinguir o que ele sugeriu, o que a pessoa permitiu e o que de fato aconteceu. Em vez de fazer do Ghost mais um app com poderes implícitos, Aurora experimenta o inverso: **apps declaram ações, a pessoa decide, e o sistema confere o resultado antes de emitir o recibo**. A primeira tarefa é deliberadamente pequena: abrir a Bancada e explicar por que ela abriu — ou não abriu — sem consultar uma IA nem ler logs de depuração.

## O que vem do SolOS existente

- O [Ghost Resolution Loop](ghost-resolution-loop.md) dá o vocabulário: objetivo, proposta, aprovação, capacidade, verificação e evidência. A fatia Aurora usa os mesmos nomes de capacidade `app.open.safe` e `app.state.read` e falha fechada em transições fora de ordem.
- O [runtime intermediário](architecture-v1.md) permanece como referência para separar política, adaptadores e apresentação. Nesta fatia, `session.c` implementa a máquina de estados; o kernel faz o papel de adaptador de entrada e saída; a Bancada tem uma interface de ação e leitura de estado.
- Shell Qt, Explorer, runtime Rust, Daemon, API Ghost, scripts GPU e ISO Linux permanecem na árvore e são referência de migração. Nenhum binário Linux, serviço Ghost ou esquema de persistência v1 é consumido pelo novo kernel. O contrato foi reimplementado em C nesta fatia, não importado como ABI e não é compatível no fio com o Daemon.

## 0.1: o que realmente roda

GRUB/Multiboot 1 → kernel próprio freestanding x86 de 32 bits → console VGA/PS/2 e COM1 → sessão de aprovação → Bancada (painel de texto embutido no kernel). A arquitetura de boot foi escolhida para a primeira VM, não como promessa de ABI ou plataforma de produção. O verificador relê um sinal da própria Bancada em RAM; não é um processo independente nem comprova visualização por uma pessoa. Na 0.1, o recibo cobria apenas a proposta atual e era volátil; recibos ainda não são assinados. Não há isolamento entre apps, privilégios, sistema de arquivos, execução de programas externos, modelos, rede, UEFI, Secure Boot ou drivers GPU. O teclado/serial da VM têm a mesma autoridade sobre a sessão; não são fronteiras de autenticação.

## Aceitação e próximos cortes

1. **0.1 — demonstrado:** boot da ISO de verdade em QEMU/BIOS/TCG, 64 MiB, sem NIC e sem disco gravável. Negar não abre, aprovar abre e verifica uma vez, repetir não reexecuta, proposta pendente não é substituída. Exercita serial e teclado PS/2. Teste host injeta falha de verificação e confirma que ela não é registrada como sucesso.
2. **Menu de intenções:** lista curta e inspecionável de apps/ações; começar pela Bancada e um Diário de recibos da sessão. Medida: outra pessoa consegue negar e depois aprovar a mesma intenção, e distinguir ambos os resultados no Diário sem consultar o terminal serial.
3. **Fronteira de apps:** mover um app para espaço de usuário, tornar a mediação observável fora do próprio app e validar a exportação/recuperação dos recibos com dispositivo virtual descartável. A partir daqui, avaliar x86_64/UEFI como novo alvo antes de hardware real; não congelar a ABI deste protótipo.
4. **Ghost sem depender de um driver novo:** portar o contrato mínimo de proposta e saída. A primeira integração real pode usar o Ghost como serviço Linux/Windows separado e autenticado, em laboratório privado, sem acesso direto a ações privilegiadas. Mantém o caminho Linux como alternativa enquanto Aurora amadurece; nada disso está ativo na 0.1.

### RONALDO: trilha separada

O [laboratório anterior](ghost-gpu-20261110.md) registrou GTX 1050 Ti de 4 GiB e inferência Vulkan no Windows. Isso é referência, não evidência de driver Linux atual nem de suporte no Aurora. Antes de implantação: reconfirmar GPU/driver e baseline CPU, medir Ghost no sistema já suportado em ambiente reversível e só depois decidir entre GPU no hospedeiro, passthrough ou suporte nativo. Teste de VM com VGA emulada não valida NVIDIA. Não instalar driver, substituir partições ou modificar o RONALDO nesta fase.

## Repetir

Veja [build e uso](../aurora/README.md). Não há publicação nem rollout; a trilha Linux não foi alterada.

## 0.2 — Explorer no kernel próprio

A ISO independente carrega um framebuffer RGB 800×600 via GRUB/Multiboot 1. O Aurora desenha o Explorer e recebe teclas PS/2; não usa Linux, Qt ou servidor gráfico no convidado. O teste QEMU confirmou Início, Arquivos → Documentos → prévia de `Boas-vindas.txt`, retorno e Apps → Bancada → negação e aprovação com verificação. A prévia vem de conteúdo embutido na imagem, não de um sistema de arquivos. A Bancada ainda é embutida; apenas o recibo em RAM é exibido. Sem mouse, persistência, GPU dedicada, rede ou integração Ghost. O Explorer Linux com mouse continua uma sessão separada.

## 0.3 — Mouse e Diário

Ponteiro PS/2 relativo, cliques de navegação e decisão e um Diário dos quatro últimos resultados, em ordem e em RAM. No QEMU, o teste nega uma proposta pelo mouse, aprova outra, confere uma única abertura verificada e lê os dois registros. O teste de host também cobre falha de verificação e substituição do registro mais antigo. A ISO continua sem NIC nem disco gravável.

## 0.4 — Primeiro armazenamento persistente

Em QEMU/BIOS, o kernel próprio já guarda um documento serial de uma linha e o Diário em uma imagem IDE descartável, explicitamente marcada pelo host. O teste encerra a primeira VM e inicia outra com a mesma imagem: restaura o texto, a recusa e a abertura verificada, sem reexecutar a Bancada nem restaurar uma autorização pendente. Também testa a volta ao snapshot anterior quando o mais novo é corrompido e verifica que uma imagem sem a marca não foi alterada. Sem disco compatível, continua funcionando em RAM. O Explorer ainda não edita o documento persistido; esse é o próximo passo antes de expandir o formato ou criar um sistema de arquivos.


## 0.5 — Leitura, edição e salvamento no Explorer

**Arquivos → Documentos → Meu documento** abre a mesma linha usada pelo serial. O rascunho é separado do estado salvo; o usuário pode salvá-lo ou descartá-lo. A interface distingue RAM de disco e mantém `Boas-vindas.txt` somente leitura. Não houve alteração no formato de snapshots. O teste de VM salva pelo teclado PS/2, encerra a instância, abre outra com a mesma imagem IDE e compara a tela reaberta e o texto serial. Sem disco, o teste cobre cancelar e salvar pelo mouse em RAM. A edição segue limitada a uma linha ASCII de até 40 caracteres e o alvo continua sendo QEMU/BIOS, sem avanço na trilha Linux, no Ghost ou no RONALDO.


## 0.6 — Bancada fora do kernel

A lógica de abertura agora vive em `workbench.bin`, um módulo Multiboot separado, sem símbolos do kernel. Em vez de trocar o kernel do Aurora por um sistema educacional ou portar seu runtime inteiro, este corte reutiliza GRUB/Multiboot e mantém o fluxo já testado de aprovação. Após a aprovação, o Aurora executa a Bancada em ring 3, com páginas próprias para código, pilha e a área onde o app publica seu estado. A única chamada disponível ao app encerra sua execução e devolve o controle ao kernel. O adaptador exige retorno normal e relê o estado publicado; nenhuma aprovação pendente é restaurada no boot. O recibo comprova esse estado da Bancada, não uma janela independente ou um efeito externo.

O QEMU verifica a aprovação gráfica, negação sem execução e falha de verificação em três casos: exceção **depois** de publicar estado, saída normal **sem** estado e ausência do módulo. O Console e o Diário seguem utilizáveis nesses casos. A edição e a persistência de documentos permanecem como na 0.5. O alvo segue BIOS/QEMU, com um único app confiável empacotado, síncrono e sem timeout. Sem processamento concorrente, execução de apps de terceiros, integração Ghost ou alterações no RONALDO.
