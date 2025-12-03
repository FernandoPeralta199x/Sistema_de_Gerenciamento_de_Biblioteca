/*
 * biblioteca.c
 *
 * Sistema de Gerenciamento de Biblioteca
 * Linguagem: C (padrão C99)
 *
 * Funcionalidades:
 * - Cadastro de livros, usuarios
 * - Empréstimos, devoluções, renovação
 * - Pesquisas (livro por código/título/autor, usuario por matrícula/nome)
 * - Listagem de empréstimos ativos
 * - Relatórios: livros mais emprestados, usuarios com empréstimos em atraso
 * - Salvamento/carregamento em arquivos (livros.txt, usuarios.txt, emprestimos.txt)
 * - Backup automático de arquivos ao salvar
 *
 * Autor (aluno): [Fernando Augusto de Oliveira Peralta]
 * 25299700-5
 * BACHARELADO EM ENGENHARIA DE SOFTWARE
 * Data: (12/11/2025)
 *
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <ctype.h>


/* ------------------ Constantes e limites ------------------ */
#define MAX_LIVROS 500
#define MAX_USUARIOS 500
#define MAX_EMPRESTIMOS 1000

#define ARQ_LIVROS "livros.txt"
#define ARQ_USUARIOS "usuarios.txt"
#define ARQ_EMPRESTIMOS "emprestimos.txt"

/* ------------------ Estruturas de dados ------------------ */

typedef struct {
    int dia;
    int mes;
    int ano;
} Data;

typedef enum { DISPONIVEL = 0, EMPRESTADO = 1 } StatusLivro;
typedef enum { ATIVO = 0, DEVOLVIDO = 1 } StatusEmprestimo;

typedef struct {
    int codigo;                         /* código único do livro */
    char titulo[101];
    char autor[81];
    char editora[61];
    int ano;
    int exemplares;                     /* total disponíveis (estoque) */
    int emprestados;                     /* quantos estão emprestados no momento */
    int emprestimos_count;              /* quantas vezes o livro foi emprestado (relatório) */
} Livro;

typedef struct {
    int matricula;
    char nome[101];
    char curso[51];
    char telefone[16];
    Data data_cadastro;
} Usuario;

typedef struct {
    int codigo;                 /* código do empréstimo */
    int matricula_usuario;
    int codigo_livro;
    Data data_emprestimo;
    Data data_prevista_devolucao;
    Data data_devolucao;        /* preenchido quando devolvido */
    int status;                 /* ATIVO/DEVOLVIDO */
    int renovacoes;             /* quantas vezes renovado */
} Emprestimo;

/* ------------------ Vetores e contadores ------------------ */
static Livro livros[MAX_LIVROS];
static int n_livros = 0;

static Usuario usuarios[MAX_USUARIOS];
static int n_usuarios = 0;

static Emprestimo emprestimos[MAX_EMPRESTIMOS];
static int n_emprestimos = 0;

/* Próximo código de empréstimo (incremental) */
static int proximo_codigo_emprestimo = 1;

/* ------------------ Funções utilitárias para datas ------------------ */

/* Verifica se ano é bissexto */
int bissexto(int ano) {
    if ((ano % 4 == 0 && ano % 100 != 0) || (ano % 400 == 0)) return 1;
    return 0;
}

/* Retorna número de dias no mês */
int dias_no_mes(int mes, int ano) {
    if (mes == 1 || mes == 3 || mes == 5 || mes == 7 || mes == 8 || mes == 10 || mes == 12) return 31;
    if (mes == 4 || mes == 6 || mes == 9 || mes == 11) return 30;
    /* fevereiro */
    return bissexto(ano) ? 29 : 28;
}

/* Compara duas datas. Retorna -1 se d1 < d2, 0 se iguais, +1 se d1 > d2 */
int compara_data(Data d1, Data d2) {
    if (d1.ano < d2.ano) return -1;
    if (d1.ano > d2.ano) return 1;
    if (d1.mes < d2.mes) return -1;
    if (d1.mes > d2.mes) return 1;
    if (d1.dia < d2.dia) return -1;
    if (d1.dia > d2.dia) return 1;
    return 0;
}

/* Adiciona n dias a uma data (considera meses/anos) */
Data adiciona_dias(Data d, int n) {
    Data res = d;
    res.dia += n;
    while (1) {
        int dim = dias_no_mes(res.mes, res.ano);
        if (res.dia <= dim) break;
        res.dia -= dim;
        res.mes++;
        if (res.mes > 12) {
            res.mes = 1;
            res.ano++;
        }
    }
    return res;
}

/* Lê data do usuario (validação básica) */
Data le_data_interativa(const char *prompt) {
    Data d;
    int ok = 0;
    do {
        printf("%s (formato DD MM AAAA): ", prompt);
        if (scanf("%d %d %d", &d.dia, &d.mes, &d.ano) != 3) {
            while (getchar() != '\n');
            printf("Entrada inválida. Tente novamente.\n");
            continue;
        }
        if (d.ano < 1900 || d.mes < 1 || d.mes > 12 || d.dia < 1 || d.dia > dias_no_mes(d.mes, d.ano)) {
            printf("Data inválida. Tente novamente.\n");
            continue;
        }
        ok = 1;
    } while (!ok);
    return d;
}

/* Obtém data atual do sistema */
Data data_atual() {
    time_t t = time(NULL);
    struct tm tm = *localtime(&t);
    Data d;
    d.dia = tm.tm_mday;
    d.mes = tm.tm_mon + 1;
    d.ano = tm.tm_year + 1900;
    return d;
}

/* Formata data em string */
void data_para_string(Data d, char *buf) {
    sprintf(buf, "%02d/%02d/%04d", d.dia, d.mes, d.ano);
}

/* ------------------ Inicializações ------------------ */

/* Inicializa vetores (apenas limpar contadores) */
void inicializa_sistema() {
    n_livros = n_usuarios = n_emprestimos = 0;
    proximo_codigo_emprestimo = 1;
}

/* ------------------ Operações com livros ------------------ */

/* Busca índice do livro por código; retorna -1 se não encontrado */
int busca_livro_por_codigo(int codigo) {
    for (int i = 0; i < n_livros; ++i) {
        if (livros[i].codigo == codigo) return i;
    }
    return -1;
}

/* Busca por título (substring, case-insensitive) - imprime matches */
void busca_livro_por_titulo(const char *titulo) {
    char lower_busca[101];
    strncpy(lower_busca, titulo, 100);
    lower_busca[100] = '\0';
    for (char *p = lower_busca; *p; ++p) *p = tolower(*p);

    int found = 0;
    for (int i = 0; i < n_livros; ++i) {
        char lower_titulo[101];
        strncpy(lower_titulo, livros[i].titulo, 100);
        lower_titulo[100] = '\0';
        for (char *p = lower_titulo; *p; ++p) *p = tolower(*p);
        if (strstr(lower_titulo, lower_busca)) {
            printf("Código: %d | Título: %s | Autor: %s | Editora: %s | Ano: %d | Disponíveis: %d\n",
                   livros[i].codigo, livros[i].titulo, livros[i].autor, livros[i].editora, livros[i].ano,
                   livros[i].exemplares - livros[i].emprestados);
            found = 1;
        }
    }
    if (!found) printf("Nenhum livro encontrado com título contendo '%s'.\n", titulo);
}

/* Busca por autor (substring) */
void busca_livro_por_autor(const char *autor) {
    char lower_busca[81];
    strncpy(lower_busca, autor, 80);
    lower_busca[80] = '\0';
    for (char *p = lower_busca; *p; ++p) *p = tolower(*p);

    int found = 0;
    for (int i = 0; i < n_livros; ++i) {
        char lower_autor[81];
        strncpy(lower_autor, livros[i].autor, 80);
        lower_autor[80] = '\0';
        for (char *p = lower_autor; *p; ++p) *p = tolower(*p);
        if (strstr(lower_autor, lower_busca)) {
            printf("Código: %d | Título: %s | Autor: %s | Editora: %s | Ano: %d | Disponíveis: %d\n",
                   livros[i].codigo, livros[i].titulo, livros[i].autor, livros[i].editora, livros[i].ano,
                   livros[i].exemplares - livros[i].emprestados);
            found = 1;
        }
    }
    if (!found) printf("Nenhum livro encontrado com autor contendo '%s'.\n", autor);
}

/* Cadastrar livro - validações básicas */
void cadastrar_livro() {
    if (n_livros >= MAX_LIVROS) {
        printf("Capacidade máxima de livros atingida.\n");
        return;
    }

    Livro novo;
    printf("Cadastro de novo livro\n");
    printf("Código (inteiro): ");
    if (scanf("%d", &novo.codigo) != 1) {
        while (getchar() != '\n');
        printf("Entrada inválida.\n");
        return;
    }
    if (busca_livro_por_codigo(novo.codigo) != -1) {
        printf("Já existe livro com esse código.\n");
        return;
    }
    while (getchar() != '\n'); /* limpar buffer */

    printf("Título: ");
    fgets(novo.titulo, sizeof(novo.titulo), stdin);
    novo.titulo[strcspn(novo.titulo, "\n")] = '\0';

    printf("Autor: ");
    fgets(novo.autor, sizeof(novo.autor), stdin);
    novo.autor[strcspn(novo.autor, "\n")] = '\0';

    printf("Editora: ");
    fgets(novo.editora, sizeof(novo.editora), stdin);
    novo.editora[strcspn(novo.editora, "\n")] = '\0';

    printf("Ano de publicação (inteiro): ");
    if (scanf("%d", &novo.ano) != 1) {
        while (getchar() != '\n');
        printf("Entrada inválida.\n");
        return;
    }

    printf("Número de exemplares (inteiro): ");
    if (scanf("%d", &novo.exemplares) != 1 || novo.exemplares < 0) {
        while (getchar() != '\n');
        printf("Entrada inválida.\n");
        return;
    }

    novo.emprestados = 0;
    novo.emprestimos_count = 0;

    livros[n_livros++] = novo;
    printf("Livro cadastrado com sucesso.\n");
}

/* Listar todos os livros */
void listar_livros() {
    if (n_livros == 0) {
        printf("Nenhum livro cadastrado.\n");
        return;
    }
    printf("Lista de livros:\n");
    for (int i = 0; i < n_livros; ++i) {
        printf("Código: %d | Título: %s | Autor: %s | Editora: %s | Ano: %d | Disponíveis: %d | Total empréstimos: %d\n",
               livros[i].codigo, livros[i].titulo, livros[i].autor, livros[i].editora, livros[i].ano,
               livros[i].exemplares - livros[i].emprestados, livros[i].emprestimos_count);
    }
}

/* ------------------ Operações com usuarios ------------------ */

/* Busca índice do usuário por matrícula; retorna -1 se não encontrado */
int busca_usuario_por_matricula(int matricula) {
    for (int i = 0; i < n_usuarios; ++i) {
        if (usuarios[i].matricula == matricula) return i;
    }
    return -1;
}

/* Busca usuarios por nome (substring) */
void busca_usuario_por_nome(const char *nome) {
    char lower_busca[101];
    strncpy(lower_busca, nome, 100);
    lower_busca[100] = '\0';
    for (char *p = lower_busca; *p; ++p) *p = tolower(*p);

    int found = 0;
    for (int i = 0; i < n_usuarios; ++i) {
        char lower_nome[101];
        strncpy(lower_nome, usuarios[i].nome, 100);
        lower_nome[100] = '\0';
        for (char *p = lower_nome; *p; ++p) *p = tolower(*p);
        if (strstr(lower_nome, lower_busca)) {
            char data_buf[16];
            data_para_string(usuarios[i].data_cadastro, data_buf);
            printf("Matrícula: %d | Nome: %s | Curso: %s | Telefone: %s | Data cadastro: %s\n",
                   usuarios[i].matricula, usuarios[i].nome, usuarios[i].curso, usuarios[i].telefone, data_buf);
            found = 1;
        }
    }
    if (!found) printf("Nenhum usuário encontrado com nome contendo '%s'.\n", nome);
}

/* Cadastrar usuário */
void cadastrar_usuario() {
    if (n_usuarios >= MAX_USUARIOS) {
        printf("Capacidade máxima de usuarios atingida.\n");
        return;
    }

    Usuario novo;
    printf("Cadastro de novo usuário\n");
    printf("Matrícula (inteiro): ");
    if (scanf("%d", &novo.matricula) != 1) {
        while (getchar() != '\n');
        printf("Entrada inválida.\n");
        return;
    }
    if (busca_usuario_por_matricula(novo.matricula) != -1) {
        printf("Já existe usuário com essa matrícula.\n");
        return;
    }
    while (getchar() != '\n');

    printf("Nome completo: ");
    fgets(novo.nome, sizeof(novo.nome), stdin);
    novo.nome[strcspn(novo.nome, "\n")] = '\0';

    printf("Curso: ");
    fgets(novo.curso, sizeof(novo.curso), stdin);
    novo.curso[strcspn(novo.curso, "\n")] = '\0';

    printf("Telefone: ");
    fgets(novo.telefone, sizeof(novo.telefone), stdin);
    novo.telefone[strcspn(novo.telefone, "\n")] = '\0';

    printf("Data de cadastro:\n");
    novo.data_cadastro = data_atual(); /* auto atribui data atual */
    char dbuf[16];
    data_para_string(novo.data_cadastro, dbuf);
    printf("Data de cadastro definida como %s\n", dbuf);

    usuarios[n_usuarios++] = novo;
    printf("Usuário cadastrado com sucesso.\n");
}

/* Listar usuarios */
void listar_usuarios() {
    if (n_usuarios == 0) {
        printf("Nenhum usuário cadastrado.\n");
        return;
    }
    printf("Lista de usuarios:\n");
    for (int i = 0; i < n_usuarios; ++i) {
        char data_buf[16];
        data_para_string(usuarios[i].data_cadastro, data_buf);
        printf("Matrícula: %d | Nome: %s | Curso: %s | Telefone: %s | Data cadastro: %s\n",
               usuarios[i].matricula, usuarios[i].nome, usuarios[i].curso, usuarios[i].telefone, data_buf);
    }
}

/* ------------------ Empréstimos e devoluções ------------------ */

/* Lista empréstimos ativos */
void listar_emprestimos_ativos() {
    int found = 0;
    for (int i = 0; i < n_emprestimos; ++i) {
        if (emprestimos[i].status == ATIVO) {
            char d_emprest[16], d_prev[16];
            data_para_string(emprestimos[i].data_emprestimo, d_emprest);
            data_para_string(emprestimos[i].data_prevista_devolucao, d_prev);
            printf("Código empréstimo: %d | Matrícula: %d | Código livro: %d | Data empréstimo: %s | Devolução prevista: %s | Renov.: %d\n",
                   emprestimos[i].codigo, emprestimos[i].matricula_usuario, emprestimos[i].codigo_livro, d_emprest, d_prev, emprestimos[i].renovacoes);
            found = 1;
        }
    }
    if (!found) printf("Nenhum empréstimo ativo.\n");
}

/* Realizar empréstimo */
void realizar_emprestimo() {
    if (n_emprestimos >= MAX_EMPRESTIMOS) {
        printf("Capacidade máxima de empréstimos atingida.\n");
        return;
    }
    int matricula, codigo_livro;
    printf("Realizar empréstimo\n");
    printf("Matrícula do usuário: ");
    if (scanf("%d", &matricula) != 1) {
        while (getchar() != '\n');
        printf("Entrada inválida.\n");
        return;
    }
    int idx_u = busca_usuario_por_matricula(matricula);
    if (idx_u == -1) {
        printf("Usuário não encontrado.\n");
        return;
    }

    printf("Código do livro: ");
    if (scanf("%d", &codigo_livro) != 1) {
        while (getchar() != '\n');
        printf("Entrada inválida.\n");
        return;
    }
    int idx_l = busca_livro_por_codigo(codigo_livro);
    if (idx_l == -1) {
        printf("Livro não encontrado.\n");
        return;
    }

    int disponiveis = livros[idx_l].exemplares - livros[idx_l].emprestados;
    if (disponiveis <= 0) {
        printf("Não há exemplares disponíveis deste livro.\n");
        return;
    }

    Emprestimo e;
    e.codigo = proximo_codigo_emprestimo++;
    e.matricula_usuario = matricula;
    e.codigo_livro = codigo_livro;
    e.data_emprestimo = data_atual();
    e.data_prevista_devolucao = adiciona_dias(e.data_emprestimo, 7); /* 7 dias */
    e.status = ATIVO;
    e.renovacoes = 0;
    /* abandonar data_devolucao (zeros) */
    e.data_devolucao.dia = e.data_devolucao.mes = e.data_devolucao.ano = 0;

    emprestimos[n_emprestimos++] = e;

    livros[idx_l].emprestados += 1;
    livros[idx_l].emprestimos_count += 1;

    printf("Empréstimo realizado com sucesso. Código empréstimo: %d\n", e.codigo);
    char dbuf[16];
    data_para_string(e.data_prevista_devolucao, dbuf);
    printf("Data prevista de devolução: %s\n", dbuf);
}

/* Realizar devolução */
void realizar_devolucao() {
    int codigo_emp;
    printf("Devolução de empréstimo\n");
    printf("Informe código do empréstimo: ");
    if (scanf("%d", &codigo_emp) != 1) {
        while (getchar() != '\n');
        printf("Entrada inválida.\n");
        return;
    }

    int idx = -1;
    for (int i = 0; i < n_emprestimos; ++i) {
        if (emprestimos[i].codigo == codigo_emp) {
            idx = i; break;
        }
    }
    if (idx == -1) {
        printf("Empréstimo não encontrado.\n");
        return;
    }
    if (emprestimos[idx].status == DEVOLVIDO) {
        printf("Empréstimo já devolvido.\n");
        return;
    }

    emprestimos[idx].status = DEVOLVIDO;
    emprestimos[idx].data_devolucao = data_atual();

    /* Atualizar inventário do livro */
    int idx_l = busca_livro_por_codigo(emprestimos[idx].codigo_livro);
    if (idx_l != -1) {
        if (livros[idx_l].emprestados > 0) livros[idx_l].emprestados--;
    }

    printf("Devolução registrada com sucesso.\n");
}

/* Renovar empréstimo: adiciona 7 dias se empréstimo ativo e não atrasado */
void renovar_emprestimo() {
    int codigo_emp;
    printf("Renovação de empréstimo\n");
    printf("Informe código do empréstimo: ");
    if (scanf("%d", &codigo_emp) != 1) {
        while (getchar() != '\n');
        printf("Entrada inválida.\n");
        return;
    }

    int idx = -1;
    for (int i = 0; i < n_emprestimos; ++i) {
        if (emprestimos[i].codigo == codigo_emp) {
            idx = i; break;
        }
    }
    if (idx == -1) {
        printf("Empréstimo não encontrado.\n");
        return;
    }
    if (emprestimos[idx].status == DEVOLVIDO) {
        printf("Empréstimo já devolvido.\n");
        return;
    }

    Data hoje = data_atual();
    if (compara_data(hoje, emprestimos[idx].data_prevista_devolucao) > 0) {
        printf("Empréstimo está em atraso e não pode ser renovado. Faça a devolução primeiro.\n");
        return;
    }

    emprestimos[idx].data_prevista_devolucao = adiciona_dias(emprestimos[idx].data_prevista_devolucao, 7);
    emprestimos[idx].renovacoes += 1;
    char buf[16];
    data_para_string(emprestimos[idx].data_prevista_devolucao, buf);
    printf("Empréstimo renovado com sucesso. Nova data prevista: %s\n", buf);
}

/* ------------------ Relatórios avançados ------------------ */

/* Relatório: livros mais emprestados (ordenar por emprestimos_count decrescente) */
void relatorio_livros_mais_emprestados() {
    if (n_livros == 0) {
        printf("Nenhum livro cadastrado.\n");
        return;
    }
    /* Cria cópia para ordenação temporária (simples) */
    Livro copia[MAX_LIVROS];
    int n = n_livros;
    for (int i = 0; i < n; ++i) copia[i] = livros[i];

    /* Sort simples (selection) */
    for (int i = 0; i < n-1; ++i) {
        for (int j = i+1; j < n; ++j) {
            if (copia[j].emprestimos_count > copia[i].emprestimos_count) {
                Livro tmp = copia[i]; copia[i] = copia[j]; copia[j] = tmp;
            }
        }
    }

    printf("Relatório: Livros mais emprestados (top 10)\n");
    int limite = n < 10 ? n : 10;
    for (int i = 0; i < limite; ++i) {
        printf("%d) Código: %d | Título: %s | Autor: %s | Total empréstimos: %d\n",
               i+1, copia[i].codigo, copia[i].titulo, copia[i].autor, copia[i].emprestimos_count);
    }
}

/* Relatório: usuarios com empréstimos em atraso */
void relatorio_usuarios_com_atraso() {
    Data hoje = data_atual();
    int flag = 0;
    printf("Relatório: usuarios com empréstimos em atraso\n");
    for (int i = 0; i < n_emprestimos; ++i) {
        if (emprestimos[i].status == ATIVO) {
            if (compara_data(hoje, emprestimos[i].data_prevista_devolucao) > 0) {
                int idx_u = busca_usuario_por_matricula(emprestimos[i].matricula_usuario);
                if (idx_u != -1) {
                    char dprev[16];
                    data_para_string(emprestimos[i].data_prevista_devolucao, dprev);
                    printf("Matrícula: %d | Nome: %s | Código Empréstimo: %d | Código Livro: %d | Devolução prevista: %s\n",
                           usuarios[idx_u].matricula, usuarios[idx_u].nome, emprestimos[i].codigo, emprestimos[i].codigo_livro, dprev);
                    flag = 1;
                }
            }
        }
    }
    if (!flag) printf("Nenhum usuário com empréstimos em atraso.\n");
}

/* Busca avançada: permite critérios múltiplos (título, autor, ano) */
void busca_avancada() {
    char titulo[101], autor[81];
    int ano;
    int filtrar_ano = 0;
    while (getchar() != '\n'); /* limpa buffer */
    printf("Busca avançada de livros\n");
    printf("Título (ou parte, ENTER para pular): ");
    fgets(titulo, sizeof(titulo), stdin);
    titulo[strcspn(titulo, "\n")] = '\0';

    printf("Autor (ou parte, ENTER para pular): ");
    fgets(autor, sizeof(autor), stdin);
    autor[strcspn(autor, "\n")] = '\0';

    printf("Ano (0 para pular): ");
    if (scanf("%d", &ano) == 1) {
        if (ano != 0) filtrar_ano = 1;
    } else {
        while (getchar() != '\n');
        filtrar_ano = 0;
    }

    if (ano > 0) filtrar_ano = 1;
    else filtrar_ano = filtrar_ano; /* keep previous decision if parsing failed */

    int encontrados = 0;
    for (int i = 0; i < n_livros; ++i) {
        int ok = 1;

        if (strlen(titulo) > 0) {
            char lower_busca[101], lower_titulo[101];
            strncpy(lower_busca, titulo, 100);
            lower_busca[100] = '\0';
            for (char *p = lower_busca; *p; ++p) *p = tolower(*p);

            strncpy(lower_titulo, livros[i].titulo, 100);
            lower_titulo[100] = '\0';
            for (char *p = lower_titulo; *p; ++p) *p = tolower(*p);

            if (!strstr(lower_titulo, lower_busca)) ok = 0;
        }

        if (ok && strlen(autor) > 0) {
            char lower_busca[81], lower_autor[81];
            strncpy(lower_busca, autor, 80);
            lower_busca[80] = '\0';
            for (char *p = lower_busca; *p; ++p) *p = tolower(*p);

            strncpy(lower_autor, livros[i].autor, 80);
            lower_autor[80] = '\0';
            for (char *p = lower_autor; *p; ++p) *p = tolower(*p);

            if (!strstr(lower_autor, lower_busca)) ok = 0;
        }

        if (ok && filtrar_ano && livros[i].ano != ano) {
            ok = 0;
        }

        if (ok) {
            printf("Código: %d | Título: %s | Autor: %s | Ano: %d | Disponíveis: %d\n",
                   livros[i].codigo, livros[i].titulo, livros[i].autor, livros[i].ano,
                   livros[i].exemplares - livros[i].emprestados);
            encontrados = 1;
        }
    }

    if (!encontrados) {
        printf("Nenhum livro encontrado com os critérios informados.\n");
    }
}

/* ------------------ Persistência (arquivos) ------------------ */

/* Função para criar backup simples: copia arquivo fonte para destino com timestamp */
void backup_arquivo(const char *arquivo) {
    FILE *f = fopen(arquivo, "r");
    if (!f) return; /* se não existe, nada a fazer */

    time_t t = time(NULL);
    struct tm tm = *localtime(&t);
    char nome_backup[256];
    sprintf(nome_backup, "%s.bkp_%04d%02d%02d%02d%02d%02d", arquivo, tm.tm_year + 1900, tm.tm_mon + 1,
            tm.tm_mday, tm.tm_hour, tm.tm_min, tm.tm_sec);

    FILE *fb = fopen(nome_backup, "w");
    if (!fb) {
        fclose(f);
        return;
    }

    int c;
    while ((c = fgetc(f)) != EOF) fputc(c, fb);

    fclose(f); fclose(fb);
    /* feedback opcional */
    printf("Backup criado: %s\n", nome_backup);
}

/* Salva livros em ARQ_LIVROS (formato CSV simples) */
void salvar_livros() {
    backup_arquivo(ARQ_LIVROS);

    FILE *f = fopen(ARQ_LIVROS, "w");
    if (!f) {
        printf("Erro ao abrir arquivo de livros para escrita.\n");
        return;
    }
    /* Formato: codigo;titulo;autor;editora;ano;exemplares;emprestados;emprestimos_count\n */
    for (int i = 0; i < n_livros; ++i) {
        fprintf(f, "%d;%s;%s;%s;%d;%d;%d;%d\n",
                livros[i].codigo, livros[i].titulo, livros[i].autor, livros[i].editora,
                livros[i].ano, livros[i].exemplares, livros[i].emprestados, livros[i].emprestimos_count);
    }
    fclose(f);
    printf("Livros salvos em %s\n", ARQ_LIVROS);
}

/* Salva usuarios em ARQ_USUARIOS */
void salvar_usuarios() {
    backup_arquivo(ARQ_USUARIOS);

    FILE *f = fopen(ARQ_USUARIOS, "w");
    if (!f) {
        printf("Erro ao abrir arquivo de usuarios para escrita.\n");
        return;
    }
    /* Formato: matricula;nome;curso;telefone;dia;mes;ano\n */
    for (int i = 0; i < n_usuarios; ++i) {
        fprintf(f, "%d;%s;%s;%s;%d;%d;%d\n",
                usuarios[i].matricula, usuarios[i].nome, usuarios[i].curso, usuarios[i].telefone,
                usuarios[i].data_cadastro.dia, usuarios[i].data_cadastro.mes, usuarios[i].data_cadastro.ano);
    }
    fclose(f);
    printf("usuarios salvos em %s\n", ARQ_USUARIOS);
}

/* Salva empréstimos em ARQ_EMPRESTIMOS */
void salvar_emprestimos() {
    backup_arquivo(ARQ_EMPRESTIMOS);

    FILE *f = fopen(ARQ_EMPRESTIMOS, "w");
    if (!f) {
        printf("Erro ao abrir arquivo de empréstimos para escrita.\n");
        return;
    }
    /* Formato:
       codigo;matricula_usuario;codigo_livro;dia_e;mes_e;ano_e;dia_prev;mes_prev;ano_prev;dia_dev;mes_dev;ano_dev;status;renovacoes\n */
    for (int i = 0; i < n_emprestimos; ++i) {
        Emprestimo *e = &emprestimos[i];
        fprintf(f, "%d;%d;%d;%d;%d;%d;%d;%d;%d;%d;%d;%d;%d\n",
                e->codigo, e->matricula_usuario, e->codigo_livro,
                e->data_emprestimo.dia, e->data_emprestimo.mes, e->data_emprestimo.ano,
                e->data_prevista_devolucao.dia, e->data_prevista_devolucao.mes, e->data_prevista_devolucao.ano,
                e->data_devolucao.dia, e->data_devolucao.mes, e->data_devolucao.ano,
                e->status, e->renovacoes);
    }
    fclose(f);
    printf("Empréstimos salvos em %s\n", ARQ_EMPRESTIMOS);
}

/* Salva todos os dados (chamada ao sair ou manualmente) */
void salvar_tudo() {
    salvar_livros();
    salvar_usuarios();
    salvar_emprestimos();
    printf("Backup automático e salvamento finalizados.\n");
}

/* Carrega livros de arquivo */
void carregar_livros() {
    FILE *f = fopen(ARQ_LIVROS, "r");
    if (!f) {
        printf("Arquivo de livros não encontrado - iniciando com lista vazia.\n");
        return;
    }
    n_livros = 0;
    char linha[1024];
    while (fgets(linha, sizeof(linha), f)) {
        if (n_livros >= MAX_LIVROS) break;
        /* strtok + parsing */
        char *p = strtok(linha, ";\n");
        if (!p) continue;
        livros[n_livros].codigo = atoi(p);

        p = strtok(NULL, ";\n"); if (!p) continue;
        strncpy(livros[n_livros].titulo, p, sizeof(livros[n_livros].titulo)-1);
        livros[n_livros].titulo[sizeof(livros[n_livros].titulo)-1] = '\0';

        p = strtok(NULL, ";\n"); if (!p) continue;
        strncpy(livros[n_livros].autor, p, sizeof(livros[n_livros].autor)-1);
        livros[n_livros].autor[sizeof(livros[n_livros].autor)-1] = '\0';

        p = strtok(NULL, ";\n"); if (!p) continue;
        strncpy(livros[n_livros].editora, p, sizeof(livros[n_livros].editora)-1);
        livros[n_livros].editora[sizeof(livros[n_livros].editora)-1] = '\0';

        p = strtok(NULL, ";\n"); if (!p) continue;
        livros[n_livros].ano = atoi(p);

        p = strtok(NULL, ";\n"); if (!p) continue;
        livros[n_livros].exemplares = atoi(p);

        p = strtok(NULL, ";\n"); if (!p) continue;
        livros[n_livros].emprestados = atoi(p);

        p = strtok(NULL, ";\n"); if (!p) continue;
        livros[n_livros].emprestimos_count = atoi(p);

        n_livros++;
    }
    fclose(f);
    printf("Livros carregados: %d\n", n_livros);
}

/* Carrega usuarios de arquivo */
void carregar_usuarios() {
    FILE *f = fopen(ARQ_USUARIOS, "r");
    if (!f) {
        printf("Arquivo de usuarios não encontrado - iniciando com lista vazia.\n");
        return;
    }
    n_usuarios = 0;
    char linha[512];
    while (fgets(linha, sizeof(linha), f)) {
        if (n_usuarios >= MAX_USUARIOS) break;
        char *p = strtok(linha, ";\n");
        if (!p) continue;
        usuarios[n_usuarios].matricula = atoi(p);

        p = strtok(NULL, ";\n"); if (!p) continue;
        strncpy(usuarios[n_usuarios].nome, p, sizeof(usuarios[n_usuarios].nome)-1);
        usuarios[n_usuarios].nome[sizeof(usuarios[n_usuarios].nome)-1] = '\0';

        p = strtok(NULL, ";\n"); if (!p) continue;
        strncpy(usuarios[n_usuarios].curso, p, sizeof(usuarios[n_usuarios].curso)-1);
        usuarios[n_usuarios].curso[sizeof(usuarios[n_usuarios].curso)-1] = '\0';

        p = strtok(NULL, ";\n"); if (!p) continue;
        strncpy(usuarios[n_usuarios].telefone, p, sizeof(usuarios[n_usuarios].telefone)-1);
        usuarios[n_usuarios].telefone[sizeof(usuarios[n_usuarios].telefone)-1] = '\0';

        p = strtok(NULL, ";\n"); if (!p) continue;
        usuarios[n_usuarios].data_cadastro.dia = atoi(p);
        p = strtok(NULL, ";\n"); if (!p) continue;
        usuarios[n_usuarios].data_cadastro.mes = atoi(p);
        p = strtok(NULL, ";\n"); if (!p) continue;
        usuarios[n_usuarios].data_cadastro.ano = atoi(p);

        n_usuarios++;
    }
    fclose(f);
    printf("usuarios carregados: %d\n", n_usuarios);
}

/* Carrega empréstimos de arquivo e atualiza proximo_codigo_emprestimo */
void carregar_emprestimos() {
    FILE *f = fopen(ARQ_EMPRESTIMOS, "r");
    if (!f) {
        printf("Arquivo de empréstimos não encontrado - iniciando com lista vazia.\n");
        return;
    }

    n_emprestimos = 0;
    char linha[1024];
    int max_codigo = 0;

    while (fgets(linha, sizeof(linha), f)) {
        if (n_emprestimos >= MAX_EMPRESTIMOS) break;

        Emprestimo *e = &emprestimos[n_emprestimos];

        int campos = sscanf(linha, "%d;%d;%d;%d;%d;%d;%d;%d;%d;%d;%d;%d;%d;%d",
                            &e->codigo,
                            &e->matricula_usuario,
                            &e->codigo_livro,
                            &e->data_emprestimo.dia,
                            &e->data_emprestimo.mes,
                            &e->data_emprestimo.ano,
                            &e->data_prevista_devolucao.dia,
                            &e->data_prevista_devolucao.mes,
                            &e->data_prevista_devolucao.ano,
                            &e->data_devolucao.dia,
                            &e->data_devolucao.mes,
                            &e->data_devolucao.ano,
                            &e->status,
                            &e->renovacoes);

        if (campos < 10) {
            printf("⚠️ Linha ignorada (formato inválido): %s\n", linha);
            continue;
        }

        if (campos < 13) {
            // Emprestimo ativo (não devolvido)
            e->data_devolucao.dia = 0;
            e->data_devolucao.mes = 0;
            e->data_devolucao.ano = 0;
            e->status = ATIVO;
            e->renovacoes = 0;
        } else if (campos == 13) {
            // Faltou apenas o campo renovacoes
            e->renovacoes = 0;
        }

        if (e->codigo > max_codigo)
            max_codigo = e->codigo;

        n_emprestimos++;
    }

    fclose(f);

    if (max_codigo >= proximo_codigo_emprestimo)
        proximo_codigo_emprestimo = max_codigo + 1;

    printf("Empréstimos carregados: %d\n", n_emprestimos);
}

/* Salva todos os dados (chamada ao sair ou manualmente) */
/* Nota: manter salvar_tudo para compatibilidade com menus anteriores */
void salvar_tudo_wrapper() {
    salvar_tudo();
}

/* ------------------ Menu principal e auxiliares ------------------ */

void menu_principal_imprimir() {
    printf("\n====================================\n");
    printf(" Sistema de Gerenciamento de Biblioteca\n");
    printf(" Vr. 1.96  \n");
    printf(" Fernando Augusto de Oliveira Peralta  \n");
    printf("====================================\n");
    printf("1. Gerenciar Livros\n");
    printf("2. Gerenciar usuarios\n");
    printf("3. Empréstimos / Devoluções\n");
    printf("4. Relatórios / Avançado\n");
    printf("5. Salvar dados (e criar backup)\n");
    printf("0. Sair (salva antes de sair)\n");
    printf("Escolha: ");
}

void menu_livros_interface();
void menu_usuarios_interface();
void menu_emprestimos_interface();
void menu_relatorios_interface();

void menu_principal() {
    int opc;
    do {
        menu_principal_imprimir();
        if (scanf("%d", &opc) != 1) { while (getchar() != '\n'); opc = -1; }
        switch (opc) {
            case 1: menu_livros_interface(); break;
            case 2: menu_usuarios_interface(); break;
            case 3: menu_emprestimos_interface(); break;
            case 4: menu_relatorios_interface(); break;
            case 5: salvar_tudo(); break;
            case 0:
                salvar_tudo();
                printf("Saindo...\n");
                break;
            default: printf("Opção inválida.\n");
        }
    } while (opc != 0);
}

/* Menu de livros */
void menu_livros_interface() {
    int opc;
    do {
        printf("\n--- Menu Livros ---\n");
        printf("1. Cadastrar livro\n");
        printf("2. Listar livros\n");
        printf("3. Buscar por código\n");
        printf("4. Buscar por título\n");
        printf("5. Buscar por autor\n");
        printf("6. Busca avançada (título/autor/ano)\n");
        printf("0. Voltar\n");
        printf("Escolha: ");
        if (scanf("%d", &opc) != 1) { while (getchar() != '\n'); opc = -1; }
        switch (opc) {
            case 1: cadastrar_livro(); break;
            case 2: listar_livros(); break;
            case 3: {
                int cod; printf("Informe código do livro: ");
                if (scanf("%d", &cod) == 1) {
                    int idx = busca_livro_por_codigo(cod);
                    if (idx == -1) printf("Livro não encontrado.\n");
                    else printf("Código: %d | Título: %s | Autor: %s | Editora: %s | Ano: %d | Disponíveis: %d\n",
                                livros[idx].codigo, livros[idx].titulo, livros[idx].autor, livros[idx].editora, livros[idx].ano,
                                livros[idx].exemplares - livros[idx].emprestados);
                } else { while (getchar() != '\n'); printf("Entrada inválida.\n"); }
                break;
            }
            case 4: {
                char busca[101];
                while (getchar() != '\n');
                printf("Título (ou parte): ");
                fgets(busca, sizeof(busca), stdin); busca[strcspn(busca, "\n")] = '\0';
                busca_livro_por_titulo(busca);
                break;
            }
            case 5: {
                char busca[81];
                while (getchar() != '\n');
                printf("Autor (ou parte): ");
                fgets(busca, sizeof(busca), stdin); busca[strcspn(busca, "\n")] = '\0';
                busca_livro_por_autor(busca);
                break;
            }
            case 6: busca_avancada(); break;
            case 0: break;
            default: printf("Opção inválida.\n");
        }
    } while (opc != 0);
}

/* Menu usuarios */
void menu_usuarios_interface() {
    int opc;
    do {
        printf("\n--- Menu usuarios ---\n");
        printf("1. Cadastrar usuário\n");
        printf("2. Listar usuarios\n");
        printf("3. Buscar por matrícula\n");
        printf("4. Buscar por nome\n");
        printf("0. Voltar\n");
        printf("Escolha: ");
        if (scanf("%d", &opc) != 1) { while (getchar() != '\n'); opc = -1; }
        switch (opc) {
            case 1: cadastrar_usuario(); break;
            case 2: listar_usuarios(); break;
            case 3: {
                int mat; printf("Informe matrícula: ");
                if (scanf("%d", &mat) == 1) {
                    int idx = busca_usuario_por_matricula(mat);
                    if (idx == -1) printf("Usuário não encontrado.\n");
                    else {
                        char dbuf[16]; data_para_string(usuarios[idx].data_cadastro, dbuf);
                        printf("Matrícula: %d | Nome: %s | Curso: %s | Telefone: %s | Data cadastro: %s\n",
                               usuarios[idx].matricula, usuarios[idx].nome, usuarios[idx].curso, usuarios[idx].telefone, dbuf);
                    }
                } else { while (getchar() != '\n'); printf("Entrada inválida.\n"); }
                break;

            }
            case 4: {
                char busca[101];
                while (getchar() != '\n');
                printf("Nome (ou parte): ");
                fgets(busca, sizeof(busca), stdin); busca[strcspn(busca, "\n")] = '\0';
                busca_usuario_por_nome(busca);
                break;
            }
            case 0: break;
            default: printf("Opção inválida.\n");
        }
    } while (opc != 0);
}

/* Menu empréstimos */
void menu_emprestimos_interface() {
    int opc;
    do {
        printf("\n--- Menu Empréstimos ---\n");
        printf("1. Realizar empréstimo\n");
        printf("2. Realizar devolução\n");
        printf("3. Renovar empréstimo\n");
        printf("4. Listar empréstimos ativos\n");
        printf("0. Voltar\n");
        printf("Escolha: ");
        if (scanf("%d", &opc) != 1) { while (getchar() != '\n'); opc = -1; }
        switch (opc) {
            case 1: realizar_emprestimo(); break;
            case 2: realizar_devolucao(); break;
            case 3: renovar_emprestimo(); break;
            case 4: listar_emprestimos_ativos(); break;
            case 0: break;
            default: printf("Opção inválida.\n");
        }
    } while (opc != 0);
}

/* Menu relatórios e avançados */
void menu_relatorios_interface() {
    int opc;
    do {
        printf("\n--- Menu Relatórios e Avançados ---\n");
        printf("1. Relatório: livros mais emprestados\n");
        printf("2. Relatório: usuarios com empréstimos em atraso\n");
        printf("3. Busca avançada de livros\n");
        printf("0. Voltar\n");
        printf("Escolha: ");
        if (scanf("%d", &opc) != 1) { while (getchar() != '\n'); opc = -1; }
        switch (opc) {
            case 1: relatorio_livros_mais_emprestados(); break;
            case 2: relatorio_usuarios_com_atraso(); break;
            case 3: busca_avancada(); break;
            case 0: break;
            default: printf("Opção inválida.\n");
        }
    } while (opc != 0);
}

/* ------------------ Versões alternativas de salvar/carregar (compatibilidade) ------------------ */
/* Para quem preferir usar um formato com '|' e datas formatadas, incluímos funções auxiliares
   abaixo (opcionais). Elas não são chamadas automaticamente; as funções primárias são as baseadas
   em ';' (padrão acima). */

/* Salvar/carregar usando formato '|' (opcional) */
void salvar_dados_formatado() {
    FILE *f;

    f = fopen(ARQ_LIVROS, "w");
    if (f) {
        for (int i = 0; i < n_livros; ++i)
            fprintf(f, "%d|%s|%s|%s|%d|%d|%d|%d\n",
                    livros[i].codigo, livros[i].titulo, livros[i].autor,
                    livros[i].editora, livros[i].ano,
                    livros[i].exemplares, livros[i].emprestados,
                    livros[i].emprestimos_count);
        fclose(f);
    }

    f = fopen(ARQ_USUARIOS, "w");
    if (f) {
        for (int i = 0; i < n_usuarios; ++i)
            fprintf(f, "%d|%s|%s|%s|%d|%d|%d\n",
                    usuarios[i].matricula, usuarios[i].nome, usuarios[i].curso,
                    usuarios[i].telefone, usuarios[i].data_cadastro.dia,
                    usuarios[i].data_cadastro.mes, usuarios[i].data_cadastro.ano);
        fclose(f);
    }

    f = fopen(ARQ_EMPRESTIMOS, "w");
    if (f) {
        for (int i = 0; i < n_emprestimos; ++i)
            fprintf(f, "%d|%d|%d|%d/%d/%d|%d/%d/%d|%d/%d/%d|%d|%d\n",
                    emprestimos[i].codigo,
                    emprestimos[i].matricula_usuario,
                    emprestimos[i].codigo_livro,
                    emprestimos[i].data_emprestimo.dia,
                    emprestimos[i].data_emprestimo.mes,
                    emprestimos[i].data_emprestimo.ano,
                    emprestimos[i].data_prevista_devolucao.dia,
                    emprestimos[i].data_prevista_devolucao.mes,
                    emprestimos[i].data_prevista_devolucao.ano,
                    emprestimos[i].data_devolucao.dia,
                    emprestimos[i].data_devolucao.mes,
                    emprestimos[i].data_devolucao.ano,
                    emprestimos[i].status,
                    emprestimos[i].renovacoes);
        fclose(f);
    }

    printf("Dados (formatado) salvos com sucesso.\n");
}

void carregar_dados_formatado() {
    FILE *f;

    f = fopen(ARQ_LIVROS, "r");
    if (f) {
        n_livros = 0;
        while (!feof(f) && n_livros < MAX_LIVROS) {
            Livro l;
            if (fscanf(f, "%d|%100[^|]|%80[^|]|%60[^|]|%d|%d|%d|%d\n",
                       &l.codigo, l.titulo, l.autor, l.editora,
                       &l.ano, &l.exemplares, &l.emprestados, &l.emprestimos_count) == 8) {
                livros[n_livros++] = l;
            } else {
                break;
            }
        }
        fclose(f);
    }

    f = fopen(ARQ_USUARIOS, "r");
    if (f) {
        n_usuarios = 0;
        while (!feof(f) && n_usuarios < MAX_USUARIOS) {
            Usuario u;
            if (fscanf(f, "%d|%100[^|]|%50[^|]|%15[^|]|%d|%d|%d\n",
                       &u.matricula, u.nome, u.curso, u.telefone,
                       &u.data_cadastro.dia, &u.data_cadastro.mes,
                       &u.data_cadastro.ano) == 7) {
                usuarios[n_usuarios++] = u;
            } else {
                break;
            }
        }
        fclose(f);
    }

    f = fopen(ARQ_EMPRESTIMOS, "r");
    if (f) {
        n_emprestimos = 0;
        int max_codigo = 0;
        while (!feof(f) && n_emprestimos < MAX_EMPRESTIMOS) {
            Emprestimo e;
            if (fscanf(f,
                       "%d|%d|%d|%d/%d/%d|%d/%d/%d|%d/%d/%d|%d|%d\n",
                       &e.codigo, &e.matricula_usuario, &e.codigo_livro,
                       &e.data_emprestimo.dia, &e.data_emprestimo.mes,
                       &e.data_emprestimo.ano,
                       &e.data_prevista_devolucao.dia,
                       &e.data_prevista_devolucao.mes,
                       &e.data_prevista_devolucao.ano,
                       &e.data_devolucao.dia, &e.data_devolucao.mes,
                       &e.data_devolucao.ano,
                       &e.status, &e.renovacoes) == 14) {
                emprestimos[n_emprestimos++] = e;
                if (e.codigo >= max_codigo) max_codigo = e.codigo;
            } else {
                break;
            }
        }
        if (max_codigo >= proximo_codigo_emprestimo) proximo_codigo_emprestimo = max_codigo + 1;
        fclose(f);
    }

    printf("Dados (formatado) carregados com sucesso.\n");
}

/* ------------------ Função principal ------------------ */

int main() {
    inicializa_sistema();
    printf("Carregando dados salvos (se existentes)...\n");
    /* Preferência: carregar usando a função de ponto-e-vírgula (padrão do sistema).
       Se preferir o formato '|' use carregar_dados_formatado(). */
    carregar_livros();
    carregar_usuarios();
    carregar_emprestimos();

    printf("Bem-vindo ao Sistema de Biblioteca!\n");
    menu_principal();

    return 0;
}
