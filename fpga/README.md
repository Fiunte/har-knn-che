# CP2 - guia passo-a-passo (ZedBoard, Vitis/Vivado 2025.1)

Raiz do repo: `~/CHE`. Tudo o que está entre `` ` `` escreve-se exatamente assim.
Onde diz `/home/USER/CHE`, troca pelo resultado de `echo ~/CHE`.

---------------------------------------------------------------------

## 0. Preparar

1. Terminal:
   ```bash
   git clone <URL_DO_REPO> ~/CHE
   mkdir -p ~/CHE/fpga/workspace ~/CHE/fpga/vivado ~/CHE/fpga/artifacts
   ```
2. (Opcional) teste do testbench no terminal:
   ```bash
   cd ~/CHE/fpga/hls
   g++ -std=c++14 -O2 -ffp-contract=off -I$XILINX_HLS/include -I. knn_v0.cpp knn_v1.cpp tb_knn.cpp -o tb_knn && ./tb_knn
   ```
   Tem de acabar com `TEST PASSED`.
3. Board files da ZedBoard: descarrega `bdf-master.zip` de https://github.com/Avnet/bdf, descomprime
   (deve existir `bdf-master/zedboard/1.5`). Só é preciso se a ZedBoard não aparecer no Vivado (passo 2.2).

---------------------------------------------------------------------

## 1. Vitis (HLS): componente, C Sim, C Synthesis, Package

### 1.1 Abrir o IDE e o workspace
1. Botão direito no ambiente de trabalho -> submenu **Vitis HLS 2025.1** -> abrir o IDE.
2. No ecrã inicial clica **Set Workspace**.
3. Escolhe a pasta `~/CHE/fpga/workspace` -> **Open** / **Select Folder**.

### 1.2 Criar o componente com o `.cfg`
1. Menu **File > New Component > HLS**.
2. Página **Name and Location**:
   - **Component name**: `hls_knn_v1`
   - **Component location**: deixa o valor por omissão (o workspace)
   - **Next**
3. Página **Configuration File**:
   - Seleciona **Existing File**
   - Campo **File**: clica **Browse** e escolhe `~/CHE/fpga/hls/hls_config_v1.cfg`
   - **Next**
4. Se aparecerem as páginas **Source Files**, **Select Part** ou **Settings**: não adiciones nem mudes nada, clica **Next** até ao fim.
   Se for obrigatório preencher: Part = `xc7z020clg484-1`, Clock = `10ns`, Uncertainty = `12%`, Top Function = `knn_v1`.
5. Página **Summary**: **Finish**.
6. Verifica no Explorer (esquerda), no componente `hls_knn_v1`:
   - Em **Sources**: `knn_v1.cpp`
   - Em **Test Bench**: `tb_knn.cpp` e `knn_v0.cpp`
   - Nenhum ficheiro a vermelho / "not found".
   Se houver ficheiros em falta: abre o `hls_config.cfg` do componente (link na `vitis-comp.json`) e põe estes caminhos
   (relativos à pasta do componente):
   ```
   syn.file=../../hls/knn_v1.cpp
   tb.file=../../hls/tb_knn.cpp
   tb.file=../../hls/knn_v0.cpp
   ```
   Grava com `Ctrl+S`.

### 1.3 C Simulation
1. Na barra vertical da esquerda clica o ícone **Vitis Flow** (o 4.º a contar de cima).
2. No dropdown do topo do **Flow** escolhe `hls_knn_v1`.
3. Em **C SIMULATION** clica **Run** (triângulo).
4. Na janela **Output** (em baixo) espera pelo fim. Tem de aparecer:
   ```
   knn_v0   ... OK
   knn_v1 (batch) ... OK
   knn_v1 (streaming) ... OK
   TEST PASSED
   ```
   Pode demorar alguns minutos.

### 1.4 C Synthesis
1. Em **C SYNTHESIS** clica **Run**. Espera (Output a mostrar `dct`-style transcript até terminar; aparece o visto verde).
2. Em **C SYNTHESIS > REPORTS** abre **Synthesis**:
   - Anota: **Timing** (Estimated clock), **Latency** (cycles), **Utilization** (BRAM, DSP, FF, LUT).
   - Interface: confirma que existem `s_axi_CTRL_BUS`, `m_axi_gmem0`, `m_axi_gmem1`.
3. Abre **Schedule Viewer** e **Function Call Graph** (mesmo menu REPORTS) para as figuras do relatório.

### 1.5 Package (gera o IP para o Vivado)
1. Em **PACKAGE** clica **Run** (se já estiver com visto verde, não é preciso).
2. Na janela **Output** confirma o caminho do IP exportado (`.zip` / pasta `hls_knn_v1`).

### 1.6 Versão V0 (só para comparação)
1. Repete 1.2 com **Component name** `hls_knn_v0` e **File** = `~/CHE/fpga/hls/hls_config_v0.cfg`.
2. Repete 1.3 (C Sim) e 1.4 (C Synthesis) com `hls_knn_v0` selecionado no dropdown do Flow. Não precisa de Package.

---------------------------------------------------------------------

## 2. Vivado 2025.1: projeto, block design, bitstream, XSA

### 2.1 Board files (só se necessário)
1. Abre o **Vivado**.
2. **Tools > Settings**.
3. Painel esquerdo: **Vivado Store** -> **Board Repository**.
4. Clica **+** (Add) -> seleciona a pasta `bdf-master` -> **Select**.
5. **Apply** -> **OK**.

### 2.2 Criar o projeto
1. **Quick Start > Create Project** -> **Next**.
2. **Project Name**:
   - **Project name**: `zed_knn_hw`
   - **Project location**: `/home/USER/CHE/fpga/vivado`
   - **Create project subdirectory** marcado
   - **Next**
3. **Project Type**: **RTL Project** -> **Next**.
4. **Add Sources** -> **Next**. **Add Constraints** -> **Next** (sem adicionar nada).
5. **Default Part**:
   - separador **Boards**
   - na caixa Search escreve `ZedBoard`
   - seleciona a linha **ZedBoard**
   - **Next**
6. **New Project Summary** -> **Finish**.

### 2.3 Adicionar o IP do HLS
1. Flow Navigator (esquerda) > **PROJECT MANAGER > Settings**.
2. Árvore da esquerda: expande **IP** -> **Repository**.
3. Em **IP Repositories** clica **+** (Add).
4. Escolhe `/home/USER/CHE/fpga/workspace/hls_knn_v1` -> **Select**.
5. Na janela **Add Repository** (deve listar 1 IP, `knn_v1`) -> **OK**.
6. **Apply** -> **OK**.
7. Verifica: **Window > IP Catalog** -> pesquisa `knn_v1` -> tem de aparecer em **User Repository**.

### 2.4 Block Design
1. Flow Navigator > **IP INTEGRATOR > Create Block Design**.
2. **Design name**: `system_bd` | **Directory**: `<Local to Project>` | **OK**.

### 2.5 Zynq PS
1. No canvas clica **+** (Add IP) ou `Ctrl+I`.
2. Escreve `zynq` -> duplo clique em **ZYNQ7 Processing System**.
3. Faixa verde no topo: **Run Block Automation** -> verifica `processing_system7_0` marcado -> **OK**.
   (aparecem `DDR` e `FIXED_IO` ligados a portas externas)

### 2.6 Ativar as portas HP0 e HP1
1. Duplo clique no bloco **processing_system7_0** (abre a janela **Re-customize IP**).
2. Painel esquerdo: **PS-PL Configuration**.
3. Expande **HP Slave AXI Interface**.
4. Marca **S AXI HP0 interface**.
5. Marca **S AXI HP1 interface**.
6. Ainda nesta janela: **Clock Configuration > PL Fabric Clocks**: `FCLK_CLK0` ativo a `100` MHz.
7. **OK**.
   (o bloco passa a ter os pinos `S_AXI_HP0` e `S_AXI_HP1`)

### 2.7 Adicionar o kernel e fazer as ligações
1. **+** (Add IP) -> escreve `knn_v1` -> duplo clique em **Knn_v1**.
2. Faixa verde: **Run Connection Automation**.
3. Na janela: marca **All Automation** e confirma cada interface:
   - `knn_v1_0/s_axi_CTRL_BUS` -> Master = `/processing_system7_0/M_AXI_GP0`
   - `knn_v1_0/m_axi_gmem0` -> Slave = `/processing_system7_0/S_AXI_HP0`
   - `knn_v1_0/m_axi_gmem1` -> Slave = `/processing_system7_0/S_AXI_HP1`
   - Clock source de todas = `/processing_system7_0/FCLK_CLK0`
4. **OK**.
5. Se a faixa verde reaparecer, repete (3) e (4) para o que faltar.
6. Botão **Regenerate Layout** (seta circular) na barra do canvas.
7. Confirma no diagrama: `gmem0` -> interconnect -> `S_AXI_HP0`; `gmem1` -> interconnect -> `S_AXI_HP1`; `s_axi_CTRL_BUS` -> `M_AXI_GP0`.

### 2.8 Endereços e validação
1. Separador **Address Editor**.
2. Expande `processing_system7_0 > Data`: `knn_v1_0/s_axi_CTRL_BUS` com **Master Base Address** atribuído (ex.: `0x4000_0000`) e **Range** `64K`.
3. Expande também `knn_v1_0 > Data`: `m_axi_gmem0` e `m_axi_gmem1` têm de estar atribuídos ao `S_AXI_HPx_..._DDR_LOWOCM`.
   Se estiverem "Unassigned": botão direito -> **Assign Address** (ou ícone **Auto Assign Address**).
4. Volta ao separador **Diagram**.
5. Clica **Validate Design** (ícone de visto).
6. Tem de dizer que a validação foi bem sucedida (sem erros nem critical warnings) -> **OK**.

### 2.9 HDL Wrapper
1. Janela **Sources** (canto superior esquerdo) -> separador **Hierarchy**.
2. Em **Design Sources** botão direito em `system_bd (system_bd.bd)` -> **Create HDL Wrapper...**
3. Seleciona **Let Vivado manage wrapper and auto-update** -> **OK**.

### 2.10 Bitstream
1. Flow Navigator (fundo) > **PROGRAM AND DEBUG > Generate Bitstream**.
2. Janela **No Implementation Results Available** -> **Yes**.
3. Janela **Launch Runs**: **Number of jobs** = nº de cores do PC -> **OK**.
4. Espera (canto superior direito: `synth_design`, `opt_design`, `route_design`, `write_bitstream`) até aparecer `write_bitstream Complete!`.
5. Na janela **Bitstream Generation Completed** clica **Cancel**.

### 2.11 Exportar o XSA
1. **File > Export > Export Hardware...** -> **Next**.
2. **Output**: seleciona **Include bitstream** -> **Next**.
3. **Files**:
   - **XSA file name**: `zed_knn_platform`
   - **Export to**: `/home/USER/CHE/fpga/artifacts`
   - **Next**
4. **Summary** -> **Finish**.
5. Confirma no terminal: `ls ~/CHE/fpga/artifacts/zed_knn_platform.xsa`
6. Fecha o Vivado.

---------------------------------------------------------------------

## 3. Vitis: plataforma, aplicação ARM, flags, execução

### 3.1 Plataforma a partir do XSA
1. Volta ao Vitis (mesmo workspace `~/CHE/fpga/workspace`).
2. **File > New Component > Platform**.
3. **Name and Location**: **Component name** `zed_platform` | location por omissão | **Next**.
4. **Hardware Design (XSA)**: **Browse** -> `~/CHE/fpga/artifacts/zed_knn_platform.xsa` -> **Next**.
5. **Operating System and Processor**: deixa **standalone** e `ps7_cortexa9_0` -> **Next**.
6. **Summary** -> **Finish**.
7. No Explorer: `zed_platform` > `ps7_cortexa9_0` > standalone BSP: confirma que o driver do `knn_v1` está na lista.

### 3.2 Compilar a plataforma
1. Ícone **Vitis Flow** (barra da esquerda) -> dropdown -> `zed_platform`.
2. Clica **Build** (martelo).
3. Espera até a Output terminar sem erros.

### 3.3 Criar a aplicação
1. **File > New Component > Application**.
2. **Name and Location**: **Component name** `knn_app` -> **Next**.
3. **Select Platform**: **Select platform from repository** -> `zed_platform` -> **Next**.
4. **Domain and Processor**: confirma `standalone_ps7_cortexa9_0` -> **Next**.
5. **Source Files**: deixa vazio -> **Next** -> **Finish**.

### 3.4 Importar os ficheiros
1. No Explorer, no componente `knn_app`, expande **Settings** e abre `vitis-comp.json`.
2. Em **Compiler Settings** clica em `UserConfig.cmake` (abre o editor).
3. Na secção de fontes clica **Add files** e escolhe estes três ficheiros (um de cada vez ou juntos):
   - `/home/USER/CHE/fpga/arm/main_arm.c`
   - `/home/USER/CHE/JACABenchSuite/sources/har-knn/knn-ver1.0a/src/knn.c`
   - `/home/USER/CHE/JACABenchSuite/sources/har-knn/knn-ver1.0a/src/utils.c`
   - `/home/USER/CHE/JACABenchSuite/sources/har-knn/knn-ver1.0a/src/features.c` (tem `minmax_normalize_point`)
   - Nota: o fluxo testado é o script `fpga/scripts/build_app.py` (sem GUI). Ele também põe a flag de link
     `-Wl,--defsym=_STACK_SIZE=0x100000` (o `get_3_NN` do baseline usa 59 KB de stack; o default é 8 KB).
4. **NÃO** marques **Copy Sources to Component** (usamos os ficheiros do repo).
5. Se não existir **Add files**: botão direito na pasta `src` do componente > **Import**/**Add Existing** e escolhe os mesmos três ficheiros.

### 3.5 Include paths (ainda em `UserConfig.cmake`)
1. Desce até **Directories** -> **Include Paths** -> **Add Item**.
2. Adiciona (um item por caminho):
   ```
   /home/USER/CHE/JACABenchSuite/sources/har-knn/knn-ver1.0a/src
   /home/USER/CHE/JACABenchSuite/sources/har-knn/scenario-wisdm
   ```

### 3.6 Defines (Symbols)
1. Ainda no `UserConfig.cmake`: secção de **Symbols** / **Definitions** (compiler definitions).
2. **Add Item**, um por linha, SEM o `-D`:
   ```
   K=3
   DT=2
   SPECIALIZED=1
   SCENARIO_FEATURES=1
   NUM_FEATURES=43
   READ=2
   DIMEM=0
   STREAMING=1
   ```
   (opcional: `USE_SQRT=0`)

### 3.7 Flags de compilação (O3 + NEON)
1. Ainda no `UserConfig.cmake`, em **Compiler Settings**:
   - **Optimization level**: `-O3` (Optimize most)
   - **Miscellaneous / Other flags**, cola exatamente:
     ```
     -O3 -mcpu=cortex-a9 -mfpu=neon -mfloat-abi=hard -ftree-vectorize -ffast-math
     ```
2. Alternativa em texto: clica o ícone `</>` (source editor) do `UserConfig.cmake`, procura `USER_COMPILE_OTHER_FLAGS` e põe lá as mesmas flags.
3. Não adiciones `-fopenmp`.
4. `Ctrl+S`.

### 3.8 Compilar a aplicação
1. Ícone **Vitis Flow** -> dropdown -> `knn_app`.
2. Em **Build** clica o ícone de build (triângulo/martelo).
3. Tem de acabar em `Build Finished successfully`.
4. Na Output da build confirma numa linha de compilação: `-O3`, `-mfpu=neon`, `-ffast-math`, `-DK=3`.

Se der erro:
- `#error "base address of the knn_v1 IP not found"`: abre `xparameters.h` da plataforma, procura `KNN`, e põe no topo do `main_arm.c`: `#define KNN_BASEADDR <macro_encontrada>`.
- `xknn_v1.h: No such file`: plataforma construída com o XSA errado ou sem rebuild (repete 3.1/3.2).
- `#error "knn_v1 implements K = 3 only"` (ou DT / SPECIALIZED): falta o define em 3.6.
- Erro de FPU/ABI no link: reconstrói a plataforma (3.2) e a aplicação (3.8).
- `train1_norm.dat: No such file`: falta o include path do `scenario-wisdm` (3.5).

### 3.9 Executar na ZedBoard
1. Liga o cabo USB-JTAG e o USB-UART da ZedBoard ao PC.
2. Interruptor `SW8` -> **ON** (LED verde acende).
3. No Vitis: **Terminal > New Terminal** e corre:
   ```bash
   ls /dev/ttyACM* /dev/ttyUSB*
   picocom -b 115200 /dev/ttyACM0
   ```
   (no micro-03 a consola da ZedBoard é `/dev/ttyACM0`; `/dev/ttyUSB0` é o chip JTAG e desaparece quando o hw_server o abre)
4. Flow (barra esquerda) -> dropdown `knn_app` -> em **RUN** clica **Run**.
5. No terminal espera pelo fim (a passagem SW no ARM é a parte demorada). Tem de aparecer:
   - `optimisation: ON ... NEON: ON ... fast-math: ON`
   - os tempos, speedups e checksums
   - `>>> TEST PASSED: FPGA classes identical to the ARM baseline <<<`
   - a linha `RESULT sw_us=... hw_stream_us=... hw_batch_total_us=... hw_batch_kernel_us=...`
6. Copia o terminal inteiro para um ficheiro. Sair do picocom: `Ctrl+A` e depois `Ctrl+X`.
7. Fecha o Vitis.

---------------------------------------------------------------------

## 4. No fim do lab

```bash
cd ~/CHE
git add fpga/artifacts fpga/README.md
git commit -m "CP2: xsa e resultados do lab"
git push
```