#ifndef NOMINMAX
#define NOMINMAX
#include <glm/common.hpp>
#include <glm/geometric.hpp>
#endif

#include <GL/glew.h>

#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>
#include <glm/ext/matrix_clip_space.hpp>
#include <glm/ext/matrix_transform.hpp>
#include <glm/ext/vector_float3.hpp>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>

#include <imgui.h>
#include <imgui_impl_glfw.h>
#include <imgui_impl_opengl2.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <glm/trigonometric.hpp>
#include <iostream>
#include <limits>
#include <vector>

// Define o valor de PI caso não esteja disponível.
#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

using namespace glm;
using namespace std;

const float ALTURA = 240.0f;
const float ESCALA = 260.0f;
const float DOMINIO = 450.0f;
const float VELOCIDADE = 280.0f;
const float RASTRO = 180.0f;

const vec3 COR_BASE(1.0f, 0.12f, 0.08f);

bool sliderPress(double mx, double my);
bool sliderDrag(double mx);
void sliderRelease();

bool iniciarInterface(GLFWwindow *window);
void desenharPainel();

// Indica se o mouse está sendo usado pelo painel.
bool interfaceUsaMouse() {
  return ImGui::GetCurrentContext() && ImGui::GetIO().WantCaptureMouse;
}

struct Slider {
  float x, y, w, h;
  float minV, maxV;
  float* value;          // variável que este slider controla
  void (*onChange)();    // chamada quando o valor muda
  bool active = false;

  bool inside(double mx, double my) const {
    return mx >= x && mx <= x + w && my >= y && my <= y + h;
  }

  void drag(double mx) {
    float t = glm::clamp(float((mx - x) / w), 0.0f, 1.0f);
    *value = minV + t * (maxV - minV);
    if (onChange) onChange();
  }

  void draw(int winW, int winH) const {
    glMatrixMode(GL_PROJECTION); glPushMatrix(); glLoadIdentity();
    glOrtho(0, winW, winH, 0, -1, 1);
    glMatrixMode(GL_MODELVIEW);  glPushMatrix(); glLoadIdentity();
    glDisable(GL_DEPTH_TEST);

    glColor3f(0.3f, 0.3f, 0.3f);                       // trilho
    glBegin(GL_QUADS);
    glVertex2f(x, y + h/2 - 2);     glVertex2f(x + w, y + h/2 - 2);
    glVertex2f(x + w, y + h/2 + 2); glVertex2f(x, y + h/2 + 2);
    glEnd();

    float hx = x + (*value - minV) / (maxV - minV) * w;
    glColor3f(1, 1, 1);                                // alça
    glBegin(GL_QUADS);
    glVertex2f(hx - 5, y);     glVertex2f(hx + 5, y);
    glVertex2f(hx + 5, y + h); glVertex2f(hx - 5, y + h);
    glEnd();

    glEnable(GL_DEPTH_TEST);
    glMatrixMode(GL_PROJECTION); glPopMatrix();
    glMatrixMode(GL_MODELVIEW);  glPopMatrix();
  }
};
Slider yawSlider{20, 20, 300, 20, -3.14159f, 3.14159f};

// ============================================================
// CAMERA
// Ponto onde o usuario estara vendo a simulacao
// ============================================================
struct Camera {
  float yaw = 0.6f, pitch = 0.4f, dist = 1800.0f;
  vec3 target = vec3(0.0f);

  // Guarda qual direção representa o alto da tela.
  vec3 cima = vec3(-sin(pitch) * cos(yaw), -sin(pitch) * sin(yaw), cos(pitch));

  // Guarda a visão e o mouse no início de cada arraste.
  float yawInicial = 0.0f, pitchInicial = 0.0f;
  float centroMouseX = 0.0f, centroMouseY = 0.0f, raioMouse = 1.0f;
  vec3 mouseInicial = vec3(0.0f, 0.0f, 1.0f);
  vec3 direcaoInicial = vec3(1.0f, 0.0f, 0.0f);
  vec3 cimaInicial = vec3(0.0f, 0.0f, 1.0f);
  vec3 direitaInicial = vec3(0.0f, 1.0f, 0.0f);
  bool arrasteIniciado = false;

  vec3 position() const {
    // Invertia a direcao do mouse
    /**
     * return target + dist * vec3(cos(pitch)*sin(yaw),
        sin(pitch),
        cos(pitch) * cos(yaw)
        );
     */
    return target + dist * vec3(cos(pitch) * cos(yaw), cos(pitch) * sin(yaw),
                                sin(pitch));
  }

  mat4 view() const {
    vec3 eye = position();

    // Fixa a câmera de lado.
    // eye = target + vec3(-1450.0f, 0.0f, 0.0f);

    return lookAt(eye, target, cima);
  }

  // Relaciona o mouse com uma esfera virtual sobre a janela.
  vec3 pontoMouse(double x, double y) const {
    float px = float(x - centroMouseX) / raioMouse;
    float py = float(centroMouseY - y) / raioMouse;
    float quadrado = px * px + py * py;

    // Suaviza o movimento mesmo quando o mouse sai da esfera virtual.
    float pz = quadrado <= 0.5f
      ? sqrt(1.0f - quadrado) : 0.5f / sqrt(quadrado);

    return normalize(vec3(px, py, pz));
  }

  // Fixa a referência quando o usuário começa a arrastar.
  void iniciarArraste(double x, double y, int largura, int altura) {
    centroMouseX = largura * 0.5f;
    centroMouseY = altura * 0.5f;
    raioMouse = std::max(1.0f, std::min(largura, altura) * 0.45f);
    mouseInicial = pontoMouse(x, y);

    yawInicial = yaw;
    pitchInicial = pitch;
    direcaoInicial = normalize(position() - target);
    cimaInicial = cima;
    direitaInicial = normalize(cross(cimaInicial, direcaoInicial));
    arrasteIniciado = true;
  }

  // Usa o início do arraste, sem acumular os giros anteriores.
  void girar(double x, double y) {
    if (!arrasteIniciado) return;

    vec3 atual = pontoMouse(x, y);
    vec3 eixo = cross(atual, mouseInicial);
    float seno = length(eixo);
    float cosseno = glm::clamp(dot(atual, mouseInicial), -1.0f, 1.0f);

    // Voltar ao mesmo ponto restaura exatamente a visão inicial.
    if (seno < 0.0000001f && cosseno > 0.0f) {
      yaw = yawInicial;
      pitch = pitchInicial;
      cima = cimaInicial;
      return;
    }

    float angulo = atan2(seno, cosseno);

    if (seno < 0.0000001f) {
      vec3 referencia = abs(mouseInicial.x) < 0.9f
        ? vec3(1.0f, 0.0f, 0.0f) : vec3(0.0f, 1.0f, 0.0f);
      eixo = normalize(cross(mouseInicial, referencia));
    } else {
      eixo /= seno;
    }

    // Converte a direção do arraste para a visão guardada no clique.
    vec3 altoInicial = normalize(cross(direcaoInicial, direitaInicial));
    vec3 eixoMundo = normalize(direitaInicial * eixo.x
      + altoInicial * eixo.y + direcaoInicial * eixo.z);
    mat4 giro = rotate(mat4(1.0f), angulo, eixoMundo);

    vec3 direcao = normalize(vec3(giro * vec4(direcaoInicial, 0.0f)));
    cima = normalize(vec3(giro * vec4(cimaInicial, 0.0f)));
    yaw = atan2(direcao.y, direcao.x);
    pitch = atan2(direcao.z, length(vec2(direcao.x, direcao.y)));
  }
};

Camera camera;
bool dragging = false;
bool arrastandoSlider = false;
double lastX = 0, lastY = 0;

void mouseButtonCallback(GLFWwindow *w, int button, int action, int) {
  if (button == GLFW_MOUSE_BUTTON_LEFT) {
    glfwGetCursorPos(w, &lastX, &lastY);
    if (interfaceUsaMouse()) {
      sliderRelease();
      dragging = false;
      arrastandoSlider = false;
      return;
    }

    if (action == GLFW_PRESS) {
      // Cada clique começa com uma captura nova do mouse.
      sliderRelease();
      // arrastandoSlider = sliderPress(lastX, lastY);
      arrastandoSlider = false;
      dragging = !arrastandoSlider;   // se clicou no slider, não orbita

      if (dragging) {
        int largura, altura;
        glfwGetWindowSize(w, &largura, &altura);
        camera.iniciarArraste(lastX, lastY, largura, altura);
      }
    } else {
      sliderRelease();
      dragging = false;
      arrastandoSlider = false;
    }
  }
}

void cursorCallback(GLFWwindow *w, double x, double y) {
  lastX = x; lastY = y;

  // Solta a captura mesmo se a liberação ocorreu fora da janela.
  if (glfwGetMouseButton(w, GLFW_MOUSE_BUTTON_LEFT) != GLFW_PRESS) {
    sliderRelease();
    dragging = false;
    arrastandoSlider = false;
    return;
  }

  if (interfaceUsaMouse() && !dragging) return;

  if (arrastandoSlider && sliderDrag(x)) {
    // o slider cuidou do movimento
  } else if (dragging) {
    camera.girar(x, y);
  }
}

void scrollCallback(GLFWwindow *, double, double yoff) {
  if (interfaceUsaMouse()) return;

  camera.dist *= (yoff > 0) ? 0.92f : 1.08f;
  camera.dist = glm::clamp(camera.dist, 300.0f, 6000.0f);
}

void keyCallback(GLFWwindow *w, int key, int, int action, int);

// ============================================================
// ENGINE
// Responsável por inicializar o ambiente gráfico e a janela.
// ============================================================

struct Engine {
  GLFWwindow *window;

  // Dimensões da janela, em pixels.
  int WIDTH = 1200;
  int HEIGHT = 720;

  // Limites do sistema de coordenadas do mundo.
  float width = 1000.0f;
  float height = 600.0f;

  float dt = 0.0f;
  double lastTime = 0.0;

  // Construtor: inicializa o GLFW, a janela e o GLEW.
  Engine() {

    // Inicializa a biblioteca GLFW.
    if (!glfwInit()) {
      cerr << "Erro ao inicializar o GLFW.\n";
      exit(EXIT_FAILURE);
    }

    // Cria a janela da aplicação.
    // Os nullptr indicam que será usada uma janela normal,
    // sem modo de ecrã inteiro nem partilha de contexto.
    window = glfwCreateWindow(WIDTH, HEIGHT, "CalcRender", nullptr, nullptr);

    // Verifica se a janela foi criada corretamente.
    if (window == nullptr) {
      cerr << "Erro ao criar a janela.\n";

      glfwTerminate();
      exit(EXIT_FAILURE);
    }

    // Define o contexto OpenGL que será utilizado.
    glfwMakeContextCurrent(window);

    // Permite ao GLEW carregar as funções do OpenGL.
    glewExperimental = GL_TRUE;

    if (glewInit() != GLEW_OK) {
      cerr << "Erro ao inicializar o GLEW.\n";

      glfwDestroyWindow(window);
      glfwTerminate();

      exit(EXIT_FAILURE);
    }

    // Esconde o que está atrás de outro objeto.
    glEnable(GL_DEPTH_TEST);

    // Suaviza a cor entre os vértices.
    glShadeModel(GL_SMOOTH);
    // Sincroniza os quadros com a tela.
    glfwSwapInterval(1);

    // Registra os controles de mouse e teclado.
    glfwSetMouseButtonCallback(window, mouseButtonCallback);
    glfwSetCursorPosCallback(window, cursorCallback);
    glfwSetScrollCallback(window, scrollCallback);
    // glfwSetKeyCallback(window, keyCallback);

    // Guarda o tempo inicial.
    lastTime = glfwGetTime();

    // Prepara os botões e campos do painel.
    if (!iniciarInterface(window)) {
      cerr << "Erro ao inicializar o painel.\n";
      glfwDestroyWindow(window);
      glfwTerminate();
      exit(EXIT_FAILURE);
    }
  }

  // Prepara a tela antes de desenhar cada quadro.
  bool run() {
    // Calcula o tempo entre dois quadros.
    double now = glfwGetTime();

    dt = float(std::clamp(now - lastTime, 0.0, 0.1));

    lastTime = now;

    int fbw, fbh;
    glfwGetFramebufferSize(window, &fbw, &fbh);

    if (fbw <= 0 || fbh <= 0) {
      glfwWaitEventsTimeout(0.05);
      return false;
    }

    // Ajusta o desenho ao tamanho atual da janela.
    glViewport(0, 0, fbw, fbh);

    // Define a cor de fundo como preto.
    glClearColor(0.0f, 0.0f, 0.0f, 1.0f);

    // troca o fundo preto por cinza.
    // glClearColor(0.2f, 0.2f, 0.2f, 1.0f);

    // Limpa o buffer de cor.
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    // mostra também o que está atrás da esfera.
    // glDisable(GL_DEPTH_TEST);

    float aspect = float(fbw) / fbh;

    // Define a perspectiva da cena.
    mat4 proj = perspective(radians(50.0f), aspect, 5.0f, 10000.0f);

    // aproxima a imagem sem mover a câmera.
    // proj = perspective(radians(25.0f), aspect, 5.0f, 10000.0f);

    glMatrixMode(GL_PROJECTION);
    glLoadMatrixf(value_ptr(proj));

    // Usa a posição atual da câmera.
    mat4 view = camera.view();

    glMatrixMode(GL_MODELVIEW);
    glLoadMatrixf(value_ptr(view));

    return true;
  }
};

// Os dois vetores recebidos devem ter tamanho 1. L aponta da superficie para a
// luz.
static float lambert(vec3 normal, vec3 L) {
  return std::max(0.0f, dot(normal, L));
}

// ============================================================
// ILUMINAÇÃO
// Ajusta a claridade e o brilho das superfícies.
// ============================================================

// Claridade nas partes sem luz direta.
const float LUZ_AMBIENTE = 0.15f;

// Força da fonte de luz.
const float INTENSIDADE_LUZ = 1.0f;

// Quanto o material responde à luz difusa.
const float DIFUSA_MATERIAL = 0.82f;

// Força da mancha de brilho. Use 0.0f para removê-la.
const float ESPECULAR_MATERIAL = 0.65f;

// Valores maiores deixam o brilho mais concentrado.
const float BRILHO_MATERIAL = 48.0f;

// Cor branca para a luz.
const vec3 COR_LUZ(1.0f, 1.0f, 1.0f);

// Distância máxima alcançada pela luz.
const float ALCANCE_LUZ = 1800.0f;

// Tamanho da esfera que representa o Sol.
const float RAIO_LUZ = 30.0f;

// Deixa o feixe mais forte ou mais discreto.
const float OPACIDADE_FEIXE = 0.36f;

// Enfraquece a luz com a distância e suaviza o final do alcance.
float atenuacaoLuz(float distancia) {
  if (ALCANCE_LUZ <= 0.0f) {
    return 0.0f;
  }

  float proporcao = std::max(0.0f, distancia) / ALCANCE_LUZ;
  float finalSuave = 1.0f - smoothstep(0.7f, 1.0f, proporcao);

  return finalSuave / (1.0f + proporcao * proporcao);
}

// Calcula a cor iluminada de um ponto da superfície.
vec3 calcularIluminacao(vec3 p, vec3 n, vec3 L, float light, float distanciaLuz) {
  // Mantém uma claridade mesmo sem luz direta.
  vec3 ambiente = COR_BASE * COR_LUZ * LUZ_AMBIENTE;

  // remove a claridade das partes escuras.
  // ambiente = vec3(0.0f);

  // Usa Lambert, a força da luz e a resposta do material.
  float intensidade = INTENSIDADE_LUZ * atenuacaoLuz(distanciaLuz);
  vec3 difusa =
      COR_BASE * COR_LUZ * (intensidade * DIFUSA_MATERIAL * light);

  // L ja aponta do ponto da superficie para a luz.
  vec3 luz = L;

  // Aponta do ponto da superfície para a câmera.
  vec3 vista = camera.position() - p;
  float distancia = length(vista);

  float especular = 0.0f;

  // Só cria brilho no lado que recebe luz direta.
  if (dot(n, luz) > 0.0f && distancia > 0.0f) {
    vista /= distancia;

    // Encontra a direção entre a luz e a câmera.
    vec3 meio = luz + vista;
    float tamanho = length(meio);

    // Evita dividir por zero se as direções se anularem.
    if (tamanho > 0.0f) {
      meio /= tamanho;

      // Calcula o brilho pelo modelo de Blinn–Phong.
      float alinhamento = std::max(0.0f, dot(n, meio));
      especular = pow(alinhamento, BRILHO_MATERIAL);
    }
  }

  // Usa a cor da luz na mancha de brilho.
  vec3 brilho = COR_LUZ * (intensidade * ESPECULAR_MATERIAL * especular);

  // remove a mancha de brilho.
  // brilho = vec3(0.0f);

  // Soma os efeitos e mantém as cores entre 0 e 1.
  return glm::clamp(ambiente + difusa + brilho, vec3(0.0f), vec3(1.0f));
}

// ============================================================
// SPHERE
// Desenha a esfera usando triângulos.
// ============================================================

struct Sphere {
  // Posição do centro da esfera.
  vec3 position;
  // Raio da esfera.
  float radius;

  // Recebe a posição inicial e define o raio.
  Sphere(vec3 pos) : position(pos), radius(250.0f) {}

  void draw(vec3 lightPos, bool usarLambert = true) {
    // Define as divisões da esfera.
    int stacks = 40, slices = 80;

    // usa menos divisões na esfera.
    // stacks = 8; slices = 12;

    // mostra somente as linhas dos triângulos.
    // glPolygonMode(GL_FRONT_AND_BACK, GL_LINE);

    for (int i = 0; i < stacks; i++) {
      // Define os dois limites da faixa.
      float phi1 = M_PI * i / stacks;
      float phi2 = M_PI * (i + 1) / stacks;

      glBegin(GL_TRIANGLE_STRIP);

      for (int j = 0; j <= slices; j++) {
        float theta = 2.0f * M_PI * j / slices;

        for (int k = 0; k < 2; k++) {
          float phi = (k == 0) ? phi1 : phi2;

          // Calcula a direção do centro até a superfície.
          vec3 n(sin(phi) * cos(theta), sin(phi) * sin(theta), cos(phi));

          // Calcula a posição do ponto na esfera.
          vec3 p = position + n * radius;

          // usa a mesma normal em toda a esfera.
          // n = vec3(-1.0f, 0.0f, 0.0f);

          /*
          // Calcula a iluminação neste ponto.
          float light = usarLambert
            ? lambert(n, lightDir)
            : 1.0f;

          // deixa toda a esfera com a mesma cor.
          // light = 1.0f;

          // mantém uma claridade mínima na sombra.
          // light = 0.1f + 0.9f * light;

          // Aplica a iluminação à cor da esfera.
          vec3 ilu(1.0f, 1.0f, 1.0f);
          vec3 c = (light > 0 ? (COR_BASE * (light*ilu)) : COR_BASE * light);

          // representa a direção das normais com cores.
          // c = (n + vec3(1.0f)) * 0.5f;

          glColor3f(c.r, c.g, c.b);
          */

          vec3 ateLuz = lightPos - p;
          float distanciaLuz = length(ateLuz);
          vec3 L = distanciaLuz > 0.0001f
            ? ateLuz / distanciaLuz : vec3(0.0f);
          float light = usarLambert ? lambert(n, L) : 1.0f;

          // Aplica a iluminação à cor da esfera.
          vec3 c = usarLambert
            ? calcularIluminacao(p, n, L, light, distanciaLuz) : COR_BASE;

          // deixa toda a esfera com a mesma cor.
          // c = COR_BASE;

          // mantém uma claridade mínima na sombra.
          // c = COR_BASE * (0.1f + 0.9f * light);

          // representa a direção das normais com cores.
          // c = (n + vec3(1.0f)) * 0.5f;

          glColor3f(c.r, c.g, c.b);
          // Adiciona o ponto à geometria.
          glVertex3f(p.x, p.y, p.z);
        }
      }

      glEnd();
    }

    // Restaura o preenchimento depois de terminar os triângulos.
    glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);
  }
};

// ============================================================
// RAIO DE LUZ
// Guarda o movimento e desenha o rastro de um raio.
// ============================================================

struct Raio {
  // Posição de onde o raio parte.
  vec3 origem;
  // Direção em que o raio viaja.
  vec3 dir;

  // Distância máxima percorrida pelo raio.
  float limite;
  // Distância já percorrida.
  float progresso;

  // Indica se o raio atingiu a superfície.
  bool atingiu;

  // Desenha o rastro do raio.
  void draw() {
    // Limita o rastro ao ponto de impacto.
    float frente = glm::clamp(progresso, 0.0f, limite);

    float cauda = glm::clamp(progresso - RASTRO, 0.0f, limite);

    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

    glDepthMask(GL_FALSE);
    glLineWidth(1.0f);

    // engrossa o rastro dos raios.
    // glLineWidth(4.0f);

    if (frente > cauda) {
      glBegin(GL_LINES);

      // Deixa o começo do rastro mais transparente.
      glColor4f(1.0f, 1.0f, 1.0f, 0.05f);

      vec3 inicio = origem + dir * cauda;
      glVertex3f(inicio.x, inicio.y, inicio.z);

      glColor4f(1.0f, 1.0f, 1.0f, 0.85f);

      vec3 fim = origem + dir * frente;
      glVertex3f(fim.x, fim.y, fim.z);

      glEnd();
    }

    glDepthMask(GL_TRUE);
    glDisable(GL_BLEND);
    glLineWidth(1.0f);

    if (atingiu) {
      // Marca onde o raio atinge a superfície.
      glPointSize(5.0f);

      // aumenta os pontos de impacto.
      // glPointSize(12.0f);

      glColor3f(1.0f, 0.55f, 0.1f);

      vec3 p = origem + dir * (limite - 0.7f);

      glBegin(GL_POINTS);
      glVertex3f(p.x, p.y, p.z);
      glEnd();

      glPointSize(1.0f);
    }
  }

  // Atualiza o movimento do raio.
  void step(float dt) {
    float passo = VELOCIDADE * dt;

    // deixa os raios mais rápidos.
    // passo *= 3.0f;

    // congela os raios.
    // passo = 0.0f;

    // Reinicia depois que o rastro desaparece.
    progresso = fmod(progresso + passo, limite + RASTRO + 100.0f);
  }
};

// ============================================================
// OBJETOS GLOBAIS
// ============================================================

vector<Raio> raios;

Engine engine;
Sphere sphere(vec3(0.0f));

// vec3 lightDir = normalize(vec3(1.0f, 0.0f, 0.0f));
vec3 lightPos(-800.0f, 0.0f, 0.0f);
float luzAz = M_PI, luzEl = 0.3f, luzDist = 900.0f;

void calcularLuz() {
  lightPos = luzDist * vec3(cos(luzEl) * cos(luzAz),
                            cos(luzEl) * sin(luzAz),
                            sin(luzEl));
}

enum class Cena { Esfera, Gaussiana };

Cena cena = Cena::Esfera;

float pontoA = -2.8f;
float pontoB = 0.35f;

bool mostrarNormal = true;
bool mostrarPlano = true;
bool mostrarRaios = true;
bool mostrarCartesiano = true;
bool mostrarCalculo = true;

bool usarLambert = true;
bool pausado = false;

// ============================================================
// CÁLCULOS DA SUPERFÍCIE
// ============================================================

// Calcula a altura da superfície.
float funcao(float x, float y) {
  return ALTURA * exp(-(x * x + y * y) / (ESCALA * ESCALA));
}

// Calcula a inclinação na direção de X.
float derivadaX(float x, float y) {
  return -2.0f * x * funcao(x, y) / (ESCALA * ESCALA);
}

// Calcula a inclinação na direção de Y.
float derivadaY(float x, float y) {
  return -2.0f * y * funcao(x, y) / (ESCALA * ESCALA);
}

// Calcula a normal a partir das derivadas.
vec3 normalFuncao(float x, float y) {
  return normalize(vec3(-derivadaX(x, y), -derivadaY(x, y), 1.0f));
}

struct PontoEstudo {
  vec3 p;
  vec3 n;
  vec3 u;
  vec3 v;
};

// Obtém o ponto, a normal e as direções do plano.
PontoEstudo pontoEstudo() {
  if (cena == Cena::Esfera) {
    vec3 n(cos(pontoB) * cos(pontoA), cos(pontoB) * sin(pontoA), sin(pontoB));

    vec3 u(-sin(pontoA), cos(pontoA), 0.0f);

    return {sphere.position + n * sphere.radius, n, u, normalize(cross(n, u))};
  }

  float x = pontoA * DOMINIO;
  float y = pontoB * DOMINIO;

  return {vec3(x, y, funcao(x, y)), normalFuncao(x, y),
          normalize(vec3(1.0f, 0.0f, derivadaX(x, y))),
          normalize(vec3(0.0f, 1.0f, derivadaY(x, y)))};
}

// calculos do ponto de estudo
string num(float v, const char *fmt = "%.2f"){
  char b[32];
  std::snprintf(b, sizeof(b), fmt, v);
  for (char *c = b; *c; c++) if (*c == '.') *c = ',';
  return b;
}

string vet(vec3 v, const char *fmt = "%.2f"){
  return "(" + num(v.x, fmt) + "; " + num(v.y, fmt) + "; " + num(v.z, fmt) + ")";
}

// Título de uma conta, a explicação curta e o resultado.
void linhaCalculo(const char *titulo, const char *explicacao, const string &valor) {
  ImGui::TextColored(ImVec4(1.0f, 0.73f, 0.23f, 1.0f), "%s", titulo);
  ImGui::TextDisabled("%s", explicacao);
  ImGui::Text("= %s", valor.c_str());
  ImGui::Spacing();
}

// Mostra, ao lado do ponto selecionado, todas as contas feitas nele.
void desenharCalculos() {
  if (!mostrarCalculo) return;

  PontoEstudo q = pontoEstudo();
  vec3 p = q.p, n = q.n;

  // --- Onde o ponto aparece na tela (mesma projeção de Engine::run) ---
  /*
  int ww, wh, fbw, fbh;
  glfwGetWindowSize(engine.window, &ww, &wh);
  glfwGetFramebufferSize(engine.window, &fbw, &fbh);
  if (ww <= 0 || wh <= 0 || fbh <= 0) return;

  mat4 proj = perspective(radians(50.0f), float(fbw) / fbh, 5.0f, 10000.0f);
  vec4 clip = proj * camera.view() * vec4(p, 1.0f);
  if (clip.w <= 0.0f) return;                     // ponto atrás da câmera

  float sx = (clip.x / clip.w * 0.5f + 0.5f) * ww;
  float sy = (1.0f - (clip.y / clip.w * 0.5f + 0.5f)) * wh;

  const float larguraPainel = 340.0f;
  float px = std::min(sx + 24.0f, ww - larguraPainel - 8.0f);
  float py = glm::clamp(sy, 200.0f, wh - 200.0f);
  */ 
  int ww, wh;
  glfwGetWindowSize(engine.window, &ww, &wh);
  if (ww <= 0 || wh <= 0) return;

  const float larguraPainel = 340.0f;

  // --- Contas ---
  vec3 ateLuz = lightPos - p;
  float d = length(ateLuz);
  vec3 L = d > 0.0001f ? ateLuz / d : vec3(0.0f);

  float nl = dot(n, L);
  float lam = lambert(n, L);
  float angulo = degrees(acos(glm::clamp(nl, -1.0f, 1.0f)));

  float atenuacao = atenuacaoLuz(d);
  float intensidade = INTENSIDADE_LUZ * atenuacao;

  vec3 ambiente = COR_BASE * COR_LUZ * LUZ_AMBIENTE;
  vec3 difusa = COR_BASE * COR_LUZ * (intensidade * DIFUSA_MATERIAL * lam);

  vec3 V = camera.position() - p;
  float dv = length(V);
  V = dv > 0.0001f ? V / dv : vec3(0.0f);

  vec3 H = L + V;
  float th = length(H);
  H = th > 0.0001f ? H / th : vec3(0.0f);

  float nh = std::max(0.0f, dot(n, H));
  float esp = nl > 0.0f ? pow(nh, BRILHO_MATERIAL) : 0.0f;
  float brilho = intensidade * ESPECULAR_MATERIAL * esp;

  vec3 cor = glm::clamp(ambiente + difusa + vec3(brilho), vec3(0.0f), vec3(1.0f));

  // --- Janela no mesmo estilo do painel de controles ---
  //ImGui::SetNextWindowPos(ImVec2(px, py), ImGuiCond_Always, ImVec2(0.0f, 0.5f));
  ImGui::SetNextWindowPos(ImVec2(ww - 12.0f, 12.0f), ImGuiCond_Always, ImVec2(1.0f, 0.0f));
  ImGui::SetNextWindowSize(ImVec2(larguraPainel, 0.0f), ImGuiCond_Always);
  ImGuiWindowFlags flags = ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize
    | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings
    | ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoInputs;

  if (ImGui::Begin("Calculos do ponto", nullptr, flags)) {
    ImGui::TextUnformatted("Cálculos no ponto selecionado");
    ImGui::Separator();

    linhaCalculo("1. Posição P",
      cena == Cena::Esfera ? "centro + N * raio" : "(x, y, f(x, y))",
      vet(p, "%.1f"));

    linhaCalculo("2. Normal N",
      cena == Cena::Esfera ? "(P - centro) / raio, vetor unitário"
                           : "(-df/dx, -df/dy, 1) normalizado",
      vet(n, "%.3f"));

    linhaCalculo("3. Vetor até a luz L",
      "(luz - P) / distância, vetor unitário", vet(L, "%.3f"));

    linhaCalculo("4. Distância d", "|luz - P|", num(d, "%.1f"));

    linhaCalculo("5. Atenuação",
      "enfraquece a luz com a distância", num(atenuacao, "%.3f"));

    linhaCalculo("6. Lambert N·L",
      "dot(N, L) = cos do ângulo; negativo vira 0",
      num(nl, "%.3f") + " -> " + num(lam, "%.3f") + "   (ângulo " + num(angulo, "%.1f") + "°)");

    linhaCalculo("7. Ambiente", "cor * luz * ambiente", vet(ambiente, "%.3f"));

    linhaCalculo("8. Difusa",
      "cor * intensidade * material * Lambert", vet(difusa, "%.3f"));

    linhaCalculo("9. Vetor meio H (Blinn-Phong)",
      "(L + V) normalizado; V aponta para a câmera", vet(H, "%.3f"));

    linhaCalculo("10. Especular",
      "intensidade * material * (N·H)^brilho",
      num(brilho, "%.3f") + "   (N·H = " + num(nh, "%.3f") + ")");

    ImGui::TextColored(ImVec4(1.0f, 0.73f, 0.23f, 1.0f), "11. Cor final");
    ImGui::TextDisabled("ambiente + difusa + especular, limitado a 0..1");
    ImGui::ColorButton("##cor", ImVec4(cor.r, cor.g, cor.b, 1.0f),
      ImGuiColorEditFlags_NoTooltip | ImGuiColorEditFlags_NoPicker, ImVec2(18.0f, 18.0f));
    ImGui::SameLine();
    ImGui::Text("= %s", vet(cor, "%.3f").c_str());
  }
  ImGui::End();
}

// Infinito indica que o raio não atingiu a superfície.
float semImpacto() { return numeric_limits<float>::infinity(); }

// Calcula onde o raio atinge a esfera.
float intersecaoEsfera(vec3 origem, vec3 direcao) {
  vec3 p = origem - sphere.position;

  float a = dot(direcao, direcao);

  if (a <= 0.0f) {
    return semImpacto();
  }

  float b = 2.0f * dot(p, direcao);

  float c = dot(p, p) - sphere.radius * sphere.radius;

  float delta = b * b - 4.0f * a * c;

  if (delta < 0.0f) {
    return semImpacto();
  }

  float raiz = sqrt(delta);

  float t1 = (-b - raiz) / (2.0f * a);
  float t2 = (-b + raiz) / (2.0f * a);

  // Escolhe o primeiro impacto à frente do raio.
  float t = t1 >= 0.0f ? t1 : (t2 >= 0.0f ? t2 : semImpacto());

  return t * sqrt(a);
}

// Compara a altura do raio com a altura da gaussiana.
float diferencaNoRaio(vec3 origem, vec3 direcao, float t) {
  vec3 p = origem + direcao * t;
  return p.z - funcao(p.x, p.y);
}

// Usa as derivadas para acompanhar essa diferença.
float inclinacaoNoRaio(vec3 origem, vec3 direcao, float t) {
  vec3 p = origem + direcao * t;

  return direcao.z
    - derivadaX(p.x, p.y) * direcao.x
    - derivadaY(p.x, p.y) * direcao.y;
}

// Procura o impacto em um trecho só de subida ou só de descida.
float intersecaoTrechoGaussiana(
  vec3 origem, vec3 direcao, float inicio, float fim
) {
  float a = diferencaNoRaio(origem, direcao, inicio);
  float b = diferencaNoRaio(origem, direcao, fim);

  if (abs(a) <= 0.0001f) {
    return inicio;
  }

  if (a * b > 0.0f) {
    return abs(b) <= 0.0001f ? fim : semImpacto();
  }

  // Reduz o intervalo pela metade até chegar ao impacto.
  for (int i = 0; i < 32; i++) {
    float meio = (inicio + fim) * 0.5f;
    float valor = diferencaNoRaio(origem, direcao, meio);

    if ((a < 0.0f) == (valor < 0.0f)) {
      inicio = meio;
      a = valor;
    } else {
      fim = meio;
    }
  }

  return (inicio + fim) * 0.5f;
}

// Calcula o primeiro impacto, inclusive com a luz inclinada.
float intersecaoGeral(vec3 origem, vec3 direcao, float alcance = 3000.0f) {
  float tamanho = length(direcao);

  if (tamanho <= 0.0f || alcance <= 0.0f) {
    return semImpacto();
  }

  direcao /= tamanho;

  vec3 minimo(-DOMINIO, -DOMINIO, 0.0f);
  vec3 maximo(DOMINIO, DOMINIO, ALTURA);

  float inicio = 0.0f;
  float fim = alcance;

  // Considera somente a região ocupada pela superfície.
  for (int eixo = 0; eixo < 3; eixo++) {
    if (abs(direcao[eixo]) < 0.0000001f) {
      if (origem[eixo] < minimo[eixo] || origem[eixo] > maximo[eixo]) {
        return semImpacto();
      }

      continue;
    }

    float a = (minimo[eixo] - origem[eixo]) / direcao[eixo];
    float b = (maximo[eixo] - origem[eixo]) / direcao[eixo];

    if (a > b) {
      std::swap(a, b);
    }

    inicio = std::max(inicio, a);
    fim = std::min(fim, b);

    if (inicio > fim) {
      return semImpacto();
    }
  }

  // Divide a busca onde a segunda derivada muda de sinal.
  vector<float> cortes = {inicio};
  float horizontal = direcao.x * direcao.x + direcao.y * direcao.y;

  if (horizontal > 0.00000001f) {
    float centro = -(origem.x * direcao.x + origem.y * direcao.y)
      / horizontal;
    float intervalo = ESCALA / sqrt(2.0f * horizontal);

    for (float t : {centro - intervalo, centro + intervalo}) {
      if (t > inicio && t < fim) {
        cortes.push_back(t);
      }
    }
  }

  cortes.push_back(fim);

  for (size_t i = 0; i + 1 < cortes.size(); i++) {
    float a = cortes[i];
    float b = cortes[i + 1];
    float da = inclinacaoNoRaio(origem, direcao, a);
    float db = inclinacaoNoRaio(origem, direcao, b);
    float divisao = b;

    if (da * db < 0.0f) {
      float esquerda = a, direita = b;

      // Localiza onde o trecho muda entre subida e descida.
      for (int j = 0; j < 32; j++) {
        float meio = (esquerda + direita) * 0.5f;
        float valor = inclinacaoNoRaio(origem, direcao, meio);

        if ((da < 0.0f) == (valor < 0.0f)) {
          esquerda = meio;
          da = valor;
        } else {
          direita = meio;
        }
      }

      divisao = (esquerda + direita) * 0.5f;
    }

    // Examina os trechos na ordem em que o raio os percorre.
    float impacto = intersecaoTrechoGaussiana(origem, direcao, a, divisao);

    if (std::isfinite(impacto)) {
      return impacto;
    }

    impacto = intersecaoTrechoGaussiana(origem, direcao, divisao, b);

    if (std::isfinite(impacto)) {
      return impacto;
    }
  }

  return semImpacto();
}

// Usa a direção +X dos raios desta cena.
float intersecaoGaussiana(vec3 origem) {
  if (abs(origem.y) > DOMINIO || origem.z <= 0.0f || origem.z > ALTURA) {
    return semImpacto();
  }

  float x2 = -ESCALA * ESCALA * log(origem.z / ALTURA) - origem.y * origem.y;

  if (x2 < 0.0f) {
    return semImpacto();
  }

  float x = sqrt(x2);

  if (x > DOMINIO) {
    return semImpacto();
  }

  for (float candidato : {-x, x}) {
    if (candidato >= origem.x) {
      return candidato - origem.x;
    }
  }

  return semImpacto();
}

// Cria os raios e calcula seus impactos.
void criarRaios() {
  // Remove os raios da cena anterior.
  vector<Raio> antigos = raios;
  raios.clear();

  for (int i = 0; i < 5; i++) {
    for (int j = 0; j < 5; j++) {
      float y = -240.0f + i * 120.0f;

      float z = cena == Cena::Esfera ? -240.0f + j * 120.0f : 30.0f + j * 45.0f;

      vec3 origem = lightPos;
      vec3 alvo(0.0f, y, z);
      vec3 dir = normalize(alvo - origem);

      // Calcula a distância até a superfície.
      float impacto = cena == Cena::Esfera ? intersecaoEsfera(origem, dir)
                                           : intersecaoGeral(origem, dir);

      // deixa os raios seguirem depois da superfície.
      // impacto = semImpacto();

      bool atingiu = std::isfinite(impacto);

      float limite = atingiu ? impacto : 1700.0f;

      // Faz os rastros começarem em posições diferentes.
      float inicio = fmod(float(i * 113 + j * 157), limite + RASTRO + 100.0f);

      int idx = i * 5 + j;
      if (idx < (int)antigos.size()) {
        inicio = antigos[idx].progresso;
      }

      raios.push_back({origem, dir, limite, inicio, atingiu});
    }
  }
}

void atualizarLuz() {
  calcularLuz();
  //criarRaios();
}

Slider sliders[3] = {
  {20, 20, 300, 20, -3.14159f, 3.14159f, &luzAz,   atualizarLuz},  // azimute
  {20, 50, 300, 20,  0.05f,    1.5f,     &luzEl,   atualizarLuz},  // elevação
  {20, 80, 300, 20,  300.0f,   1500.0f,  &luzDist, atualizarLuz},  // distância
};

// Devolve true se o clique foi em algum slider.
bool sliderPress(double mx, double my) {
  for (auto &s : sliders)
    if (s.inside(mx, my)) { s.active = true; s.drag(mx); return true; }
  return false;
}

// Devolve true se algum slider está sendo arrastado.
bool sliderDrag(double mx) {
  for (auto &s : sliders)
    if (s.active) { s.drag(mx); return true; }
  return false;
}

void sliderRelease() {
  for (auto &s : sliders) s.active = false;
}

// Troca a superfície e ajusta o ponto selecionado.
void selecionarCena(Cena nova) {
  cena = nova;

  pontoA = cena == Cena::Esfera ? -2.8f : -0.35f;
  pontoB = cena == Cena::Esfera ? 0.35f : -0.20f;

  // criarRaios();
}

// Processa as teclas pressionadas.
void keyCallback(GLFWwindow *w, int key, int, int action, int) {
  if (action != GLFW_PRESS) {
    return;
  }

  switch (key) {
  case GLFW_KEY_ESCAPE:
    glfwSetWindowShouldClose(w, GLFW_TRUE);
    break;

  case GLFW_KEY_1:
    selecionarCena(Cena::Esfera);
    break;

  case GLFW_KEY_2:
    selecionarCena(Cena::Gaussiana);
    break;

  case GLFW_KEY_N:
    mostrarNormal = !mostrarNormal;
    break;

  case GLFW_KEY_P:
    mostrarPlano = !mostrarPlano;
    break;

  case GLFW_KEY_R:
    mostrarRaios = !mostrarRaios;
    break;

  case GLFW_KEY_L:
    usarLambert = !usarLambert;
    break;

  case GLFW_KEY_SPACE:
    pausado = !pausado;
    break;

  case GLFW_KEY_HOME:
    camera = Camera{};
    break;
  }
}

// Move o ponto selecionado pelas setas do teclado.
void moverPonto(float dt) {
  float passo = (cena == Cena::Esfera ? 1.0f : 0.6f) * dt;

  if (glfwGetKey(engine.window, GLFW_KEY_LEFT) == GLFW_PRESS)
    pontoA -= passo;

  if (glfwGetKey(engine.window, GLFW_KEY_RIGHT) == GLFW_PRESS)
    pontoA += passo;

  if (glfwGetKey(engine.window, GLFW_KEY_UP) == GLFW_PRESS)
    pontoB += passo;

  if (glfwGetKey(engine.window, GLFW_KEY_DOWN) == GLFW_PRESS)
    pontoB -= passo;

  if (cena == Cena::Esfera) {
    pontoA = remainder(pontoA, 2.0f * float(M_PI));
    pontoB = glm::clamp(pontoB, -1.45f, 1.45f);
  } else {
    pontoA = glm::clamp(pontoA, -1.0f, 1.0f);
    pontoB = glm::clamp(pontoB, -1.0f, 1.0f);
  }
}

// ============================================================
// DESENHO DA GAUSSIANA E DO PLANO
// ============================================================

void vertice(vec3 p) { glVertex3f(p.x, p.y, p.z); }

// Mostra o caminho da luz com várias camadas transparentes.
void desenharFeixe() {
  if (!mostrarRaios || INTENSIDADE_LUZ <= 0.0f || ALCANCE_LUZ <= RAIO_LUZ) return;

  const int camadas = 24, lados = 40, trechos = 12;
  vec3 alvo = cena == Cena::Esfera
    ? sphere.position : vec3(0.0f, 0.0f, ALTURA * 0.5f);
  float raioAlvo = cena == Cena::Esfera
    ? sphere.radius : length(vec3(DOMINIO, DOMINIO, ALTURA * 0.5f));

  float distancia = length(alvo - lightPos);
  if (distancia <= 0.0001f) return;

  vec3 eixo = (alvo - lightPos) / distancia;
  vec3 referencia = abs(eixo.z) < 0.9999f
    ? vec3(0.0f, 0.0f, 1.0f) : vec3(0.0f, 1.0f, 0.0f);
  vec3 horizontal = normalize(cross(referencia, eixo));
  vec3 vertical = normalize(cross(eixo, horizontal));

  // Ajusta a abertura para acompanhar o tamanho do objeto.
  float abertura = asin(glm::clamp(raioAlvo / distancia, 0.0f, 0.95f));
  abertura = glm::clamp(abertura * 1.07f, radians(12.0f), radians(60.0f));

  struct Amostra {
    vec3 direcao;
    float limite;
  };

  static vector<Amostra> amostras;
  static vec3 ultimaPosicao(0.0f), ultimoAlvo(0.0f);
  static float ultimoRaio = -1.0f;
  static Cena ultimaCena = Cena::Esfera;

  // Recalcula os contatos somente quando a luz ou o objeto muda.
  if (amostras.empty() || length(lightPos - ultimaPosicao) > 0.0001f
      || length(alvo - ultimoAlvo) > 0.0001f
      || raioAlvo != ultimoRaio || cena != ultimaCena) {
    amostras.resize(camadas * lados);

    for (int camada = 0; camada < camadas; camada++) {
      float raio = (camada + 0.5f) / camadas;

      for (int i = 0; i < lados; i++) {
        float angulo = 2.0f * M_PI * i / lados;
        vec3 lateral = horizontal * cos(angulo) + vertical * sin(angulo);
        vec3 direcao = normalize(eixo + lateral * (tan(abertura) * raio));

        float impacto = cena == Cena::Esfera
          ? intersecaoEsfera(lightPos, direcao)
          : intersecaoGeral(lightPos, direcao, ALCANCE_LUZ);

        float limite = std::isfinite(impacto)
          ? std::min(impacto, ALCANCE_LUZ) : ALCANCE_LUZ;

        amostras[camada * lados + i] = {direcao, limite};
      }
    }

    ultimaPosicao = lightPos;
    ultimoAlvo = alvo;
    ultimoRaio = raioAlvo;
    ultimaCena = cena;
  }

  // Guarda os ajustes para não afetar os outros desenhos.
  glPushAttrib(GL_ENABLE_BIT | GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT
               | GL_CURRENT_BIT | GL_POLYGON_BIT);
  glEnable(GL_DEPTH_TEST);
  glDisable(GL_CULL_FACE);
  glEnable(GL_BLEND);
  glBlendFunc(GL_SRC_ALPHA, GL_ONE);
  glDepthMask(GL_FALSE);

  for (int camada = 0; camada < camadas; camada++) {
    float raio = (camada + 0.5f) / camadas;
    float borda = (1.0f - raio * raio) * (1.0f - raio * raio);

    for (int i = 0; i < lados; i++) {
      glBegin(GL_TRIANGLE_STRIP);

      for (int j = 0; j <= trechos; j++) {
        float t = float(j) / trechos;

        for (int k = 0; k < 2; k++) {
          const Amostra &a = amostras[camada * lados + (i + k) % lados];
          float inicio = RAIO_LUZ;
          float caminho = inicio + std::max(0.0f, a.limite - inicio) * t;
          // Divide o brilho entre as camadas.
          float alpha = a.limite > inicio
            ? (OPACIDADE_FEIXE / camadas) * INTENSIDADE_LUZ
              * borda * atenuacaoLuz(caminho)
            : 0.0f;

          // O feixe fica mais suave nas bordas e longe da fonte.
          glColor4f(1.0f, 0.78f, 0.35f, glm::clamp(alpha, 0.0f, 1.0f));
          vertice(lightPos + a.direcao * caminho);
        }
      }

      glEnd();
    }
  }

  glPopAttrib();
}

// Desenha o Sol como uma esfera luminosa com um halo suave.
void desenharLuz() {
  glPushAttrib(GL_ENABLE_BIT | GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT
               | GL_CURRENT_BIT | GL_POLYGON_BIT);
  glEnable(GL_DEPTH_TEST);
  glDisable(GL_BLEND);
  glDisable(GL_CULL_FACE);
  glDepthMask(GL_TRUE);

  mat4 view = camera.view();
  vec3 direita(view[0][0], view[1][0], view[2][0]);
  vec3 cima(view[0][1], view[1][1], view[2][1]);
  vec3 frente(view[0][2], view[1][2], view[2][2]);
  vec3 vista = camera.position() - lightPos;
  float distancia = length(vista);
  vista = distancia > 0.0001f ? vista / distancia : frente;
  float emissao = glm::clamp(INTENSIDADE_LUZ, 0.0f, 1.0f);

  const int faixas = 18, divisoes = 36;
  for (int i = 0; i < faixas; i++) {
    glBegin(GL_TRIANGLE_STRIP);

    for (int j = 0; j <= divisoes; j++) {
      float theta = 2.0f * M_PI * j / divisoes;

      for (int k = 0; k < 2; k++) {
        float phi = M_PI * (i + k) / faixas;
        vec3 n(sin(phi) * cos(theta), sin(phi) * sin(theta), cos(phi));
        float centro = pow(std::max(0.0f, dot(n, vista)), 0.55f);

        // O centro é claro e a borda fica alaranjada.
        vec3 cor = mix(vec3(1.0f, 0.40f, 0.03f),
                       vec3(1.0f, 0.98f, 0.78f), centro) * emissao;
        glColor3f(cor.r, cor.g, cor.b);
        vertice(lightPos + n * RAIO_LUZ);
      }
    }

    glEnd();
  }

  // Acrescenta um brilho que desaparece aos poucos ao redor do Sol.
  glEnable(GL_BLEND);
  glBlendFunc(GL_SRC_ALPHA, GL_ONE);
  glDepthMask(GL_FALSE);
  vec3 centroHalo = lightPos + frente * (RAIO_LUZ + 0.5f);
  float alpha = glm::clamp(0.28f * INTENSIDADE_LUZ, 0.0f, 0.65f);

  glBegin(GL_TRIANGLE_FAN);
  glColor4f(1.0f, 0.60f, 0.12f, alpha);
  vertice(centroHalo);

  for (int i = 0; i <= 64; i++) {
    float angulo = 2.0f * M_PI * i / 64;
    glColor4f(1.0f, 0.45f, 0.05f, 0.0f);
    vertice(centroHalo + (direita * cos(angulo) + cima * sin(angulo)) * 100.0f);
  }

  glEnd();
  glPopAttrib();

  // Desenho antigo, mantido para comparação.
  /*
  glPointSize(12.0f);
  glColor3f(1.0f, 1.0f, 0.3f);
  glBegin(GL_POINTS);
  vertice(lightPos);
  glEnd();
  glPointSize(1.0f);
  */
}

// Desenha a gaussiana usando vários triângulos.
void desenharGaussiana() {
  const int faixas = 48, divisoes = 96;

  // mostra os triângulos da gaussiana.
  // glPolygonMode(GL_FRONT_AND_BACK, GL_LINE);

  for (int i = 0; i < faixas; i++) {
    glBegin(GL_TRIANGLE_STRIP);

    for (int j = 0; j <= divisoes; j++) {
      for (int k = 0; k < 2; k++) {
        float x = -DOMINIO + 2.0f * DOMINIO * j / divisoes;

        float y = -DOMINIO + 2.0f * DOMINIO * (i + k) / faixas;

        /*
        vec3 n = normalFuncao(x, y);

        float light = usarLambert
          ? lambert(n, lightDir)
          : 1.0f;

        vec3 c = COR_BASE * light;

        // representa as normais da gaussiana com cores.
        // c = (n + vec3(1.0f)) * 0.5f;

        glColor3f(c.r, c.g, c.b);
        vertice(vec3(x, y, funcao(x, y)));
        */

        vec3 n = normalFuncao(x, y);
        vec3 p(x, y, funcao(x, y));

        vec3 ateLuz = lightPos - p;
        float distanciaLuz = length(ateLuz);
        vec3 L = distanciaLuz > 0.0001f
          ? ateLuz / distanciaLuz : vec3(0.0f);

        float light = usarLambert ? lambert(n, L) : 1.0f;

        vec3 c = usarLambert
          ? calcularIluminacao(p, n, L, light, distanciaLuz) : COR_BASE;

        // representa as normais da gaussiana com cores.
        // c = (n + vec3(1.0f)) * 0.5f;

        glColor3f(c.r, c.g, c.b);
        vertice(p);
      }
    }

    glEnd();
  }

  glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);
}

// Desenha o plano tangente, a normal e o ponto selecionado.
void desenharEstudo() {
  PontoEstudo q = pontoEstudo();

  // Desenha o plano tangente.
  if (mostrarPlano) {
    vec3 u = q.u * 110.0f;
    vec3 v = q.v * 110.0f;

    // aumenta o plano tangente.
    // u *= 2.0f; v *= 2.0f;

    float alpha = 0.35f;

    // tira a transparência do plano.
    // alpha = 1.0f;

    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

    glDepthMask(GL_FALSE);

    // Evita piscadas onde o plano encosta na superfície.
    glEnable(GL_POLYGON_OFFSET_FILL);
    glPolygonOffset(-1.0f, -1.0f);

    glColor4f(0.1f, 0.65f, 1.0f, alpha);

    glBegin(GL_TRIANGLES);

    vertice(q.p - u - v);
    vertice(q.p + u - v);
    vertice(q.p + u + v);

    vertice(q.p - u - v);
    vertice(q.p + u + v);
    vertice(q.p - u + v);

    glEnd();

    glDisable(GL_POLYGON_OFFSET_FILL);

    glDepthMask(GL_TRUE);
    glDisable(GL_BLEND);
  }

  // Desenha a seta da normal.
  if (mostrarNormal) {
    vec3 ponta = q.p + q.n * 130.0f;

    // aumenta a seta da normal.
    // ponta = q.p + q.n * 260.0f;

    glColor3f(1.0f, 0.9f, 0.1f);

    glBegin(GL_LINES);

    vertice(q.p + q.n);
    vertice(ponta);

    vertice(ponta);
    vertice(ponta - q.n * 20.0f + q.u * 9.0f);

    vertice(ponta);
    vertice(ponta - q.n * 20.0f - q.u * 9.0f);

    glEnd();
  }

  // Marca o ponto selecionado em verde.
  glPointSize(8.0f);
  glColor3f(0.2f, 1.0f, 0.4f);

  glBegin(GL_POINTS);
  vertice(q.p + q.n * 1.5f);
  glEnd();

  glPointSize(1.0f);
}

// ============================================================
// GRADE E EIXOS
// Mostram a posição dos objetos no espaço.
// ============================================================

// Desenha a grade no plano XY, na altura Z = 0.
void desenharGrade() {
  const int limite = 600;
  const int espacamento = 50;

  // Guarda os ajustes de desenho usados pela cena.
  glPushAttrib(GL_ENABLE_BIT | GL_CURRENT_BIT | GL_LINE_BIT
               | GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

  glEnable(GL_DEPTH_TEST);
  glDepthMask(GL_TRUE);
  glDepthFunc(GL_LEQUAL);

  glDisable(GL_LIGHTING);
  glEnable(GL_BLEND);
  glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

  glLineWidth(1.0f);
  glBegin(GL_LINES);

  for (int posicao = -limite; posicao <= limite; posicao += espacamento) {
    // Destaca uma linha a cada 100 unidades.
    float alpha = posicao % 100 == 0 ? 0.60f : 0.35f;
    glColor4f(0.38f, 0.42f, 0.48f, alpha);

    // Linha paralela ao eixo X.
    vertice(vec3(-limite, posicao, 0.0f));
    vertice(vec3(limite, posicao, 0.0f));

    // Linha paralela ao eixo Y.
    vertice(vec3(posicao, -limite, 0.0f));
    vertice(vec3(posicao, limite, 0.0f));
  }

  glEnd();

  // Restaura os ajustes anteriores.
  glPopAttrib();
}

// Mantém as letras dos eixos viradas para a câmera.
void desenharLetraEixo(char letra, vec3 posicao) {
  mat4 view = camera.view();

  vec3 direita =
    vec3(view[0][0], view[1][0], view[2][0]) * 20.0f;

  vec3 cima =
    vec3(view[0][1], view[1][1], view[2][1]) * 20.0f;

  glBegin(GL_LINES);

  if (letra == 'X') {
    vertice(posicao - direita - cima);
    vertice(posicao + direita + cima);

    vertice(posicao - direita + cima);
    vertice(posicao + direita - cima);

  } else if (letra == 'Y') {
    vertice(posicao - direita + cima);
    vertice(posicao);

    vertice(posicao + direita + cima);
    vertice(posicao);

    vertice(posicao);
    vertice(posicao - cima);

  } else if (letra == 'Z') {
    vertice(posicao - direita + cima);
    vertice(posicao + direita + cima);

    vertice(posicao + direita + cima);
    vertice(posicao - direita - cima);

    vertice(posicao - direita - cima);
    vertice(posicao + direita - cima);
  }

  glEnd();
}

// Desenha os três eixos, com setas e letras nas pontas positivas.
void desenharEixos() {
  const float tamanho = 600.0f;
  const float ponta = 20.0f;

  // Guarda os ajustes de desenho usados pela cena.
  glPushAttrib(GL_ENABLE_BIT | GL_CURRENT_BIT | GL_LINE_BIT
               | GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

  glEnable(GL_DEPTH_TEST);
  glDepthMask(GL_TRUE);
  glDepthFunc(GL_LEQUAL);

  glDisable(GL_LIGHTING);
  glDisable(GL_BLEND);

  glLineWidth(2.0f);
  glBegin(GL_LINES);

  // Eixo X: vermelho.
  glColor3f(1.0f, 0.25f, 0.25f);

  vertice(vec3(-tamanho, 0.0f, 0.0f));
  vertice(vec3(tamanho, 0.0f, 0.0f));

  // Seta do eixo X.
  vertice(vec3(tamanho, 0.0f, 0.0f));
  vertice(vec3(tamanho - ponta, ponta, 0.0f));

  vertice(vec3(tamanho, 0.0f, 0.0f));
  vertice(vec3(tamanho - ponta, -ponta, 0.0f));

  // Eixo Y: verde.
  glColor3f(0.25f, 0.90f, 0.45f);

  vertice(vec3(0.0f, -tamanho, 0.0f));
  vertice(vec3(0.0f, tamanho, 0.0f));

  // Seta do eixo Y.
  vertice(vec3(0.0f, tamanho, 0.0f));
  vertice(vec3(ponta, tamanho - ponta, 0.0f));

  vertice(vec3(0.0f, tamanho, 0.0f));
  vertice(vec3(-ponta, tamanho - ponta, 0.0f));

  // Eixo Z: azul.
  glColor3f(0.30f, 0.65f, 1.0f);

  vertice(vec3(0.0f, 0.0f, -tamanho));
  vertice(vec3(0.0f, 0.0f, tamanho));

  // Seta do eixo Z.
  vertice(vec3(0.0f, 0.0f, tamanho));
  vertice(vec3(ponta, 0.0f, tamanho - ponta));

  vertice(vec3(0.0f, 0.0f, tamanho));
  vertice(vec3(-ponta, 0.0f, tamanho - ponta));

  glEnd();

  // Mantém as letras visíveis sobre a cena.
  glDisable(GL_DEPTH_TEST);
  glDepthMask(GL_FALSE);

  glColor3f(1.0f, 0.25f, 0.25f);
  desenharLetraEixo('X', vec3(tamanho + 45.0f, 0.0f, 0.0f));

  glColor3f(0.25f, 0.90f, 0.45f);
  desenharLetraEixo('Y', vec3(0.0f, tamanho + 45.0f, 0.0f));

  glColor3f(0.30f, 0.65f, 1.0f);
  desenharLetraEixo('Z', vec3(0.0f, 0.0f, tamanho + 45.0f));

  // Restaura os ajustes anteriores.
  glPopAttrib();
}

// ============================================================
// PAINEL DE CONTROLES
// Ajusta a superfície, a luz e o que aparece na cena.
// ============================================================

bool iniciarInterface(GLFWwindow *window) {
  IMGUI_CHECKVERSION();
  ImGui::CreateContext();
  ImGui::GetIO().IniFilename = nullptr;
  ImGui::GetIO().LogFilename = nullptr;
  ImGui::GetIO().ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
  ImGui::StyleColorsDark();

  // Usa uma fonte do sistema quando ela está disponível.
  const char *fontes[] = {
    "C:/Windows/Fonts/segoeui.ttf",
    "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf",
    "/usr/share/fonts/TTF/DejaVuSans.ttf"
  };
  for (const char *caminho : fontes) {
    FILE *arquivo = std::fopen(caminho, "rb");
    if (!arquivo) continue;
    std::fclose(arquivo);
    if (ImGui::GetIO().Fonts->AddFontFromFileTTF(caminho, 14.0f)) break;
  }

  ImGuiStyle &style = ImGui::GetStyle();
  style.WindowPadding = ImVec2(10.0f, 10.0f);
  style.ItemSpacing = ImVec2(4.0f, 4.0f);
  style.FramePadding = ImVec2(5.0f, 3.0f);
  style.WindowRounding = 8.0f;
  style.FrameRounding = 4.0f;
  style.GrabRounding = 6.0f;
  style.GrabMinSize = 10.0f;
  style.Colors[ImGuiCol_WindowBg] = ImVec4(0.07f, 0.075f, 0.09f, 0.96f);
  style.Colors[ImGuiCol_Border] = ImVec4(0.40f, 0.42f, 0.46f, 1.0f);
  style.Colors[ImGuiCol_FrameBg] = ImVec4(0.17f, 0.18f, 0.20f, 1.0f);
  style.Colors[ImGuiCol_FrameBgHovered] = ImVec4(0.25f, 0.26f, 0.28f, 1.0f);
  style.Colors[ImGuiCol_FrameBgActive] = ImVec4(0.30f, 0.27f, 0.20f, 1.0f);
  style.Colors[ImGuiCol_Button] = ImVec4(0.20f, 0.21f, 0.23f, 1.0f);
  style.Colors[ImGuiCol_ButtonHovered] = ImVec4(0.38f, 0.30f, 0.15f, 1.0f);
  style.Colors[ImGuiCol_ButtonActive] = ImVec4(0.60f, 0.43f, 0.12f, 1.0f);
  style.Colors[ImGuiCol_SliderGrab] = ImVec4(1.0f, 0.73f, 0.23f, 1.0f);
  style.Colors[ImGuiCol_SliderGrabActive] = ImVec4(1.0f, 0.83f, 0.40f, 1.0f);
  style.Colors[ImGuiCol_CheckMark] = ImVec4(1.0f, 0.73f, 0.23f, 1.0f);

  // O painel recebe os eventos e encaminha os demais à câmera.
  if (!ImGui_ImplGlfw_InitForOpenGL(window, true)) {
    ImGui::DestroyContext();
    return false;
  }

  if (!ImGui_ImplOpenGL2_Init()) {
    ImGui_ImplGlfw_Shutdown();
    ImGui::DestroyContext();
    return false;
  }

  return true;
}

// Mostra números com vírgula nos campos e nos limites.
void formatarNumero(char *texto, size_t tamanho, float valor, const char *formato) {
  std::snprintf(texto, tamanho, formato, valor);
  for (size_t i = 0; texto[i] != '\0'; i++) {
    if (texto[i] == '.') texto[i] = ',';
  }
}

// Aceita números, sinal e separador decimal.
int filtrarNumero(ImGuiInputTextCallbackData *dados) {
  if (dados->EventChar == ',') dados->EventChar = '.';
  unsigned int c = dados->EventChar;
  return (c >= '0' && c <= '9') || c == '.' || c == '-' || c == '+' ? 0 : 1;
}

// Cada ajuste tem nome, explicação, botões, slider e campo numérico.
void desenharControleLuz(int indice, const char *titulo, const char *descricao,
                        float passo, const char *formato) {
  struct Entrada {
    char texto[32] = {};
    bool editando = false;
  };
  static Entrada entradas[3];
  Entrada &entrada = entradas[indice];
  Slider &s = sliders[indice];
  bool alterou = false;
  ImGui::PushID(indice);
  ImGui::TextUnformatted(titulo);
  ImGui::SameLine();
  ImGui::TextDisabled("(?)");
  if (ImGui::IsItemHovered()) ImGui::SetTooltip("%s", descricao);

  float botao = 20.0f;
  float campo = 62.0f;
  float espaco = ImGui::GetStyle().ItemSpacing.x;
  float trilho = ImGui::GetContentRegionAvail().x - 2 * botao - campo - 3 * espaco;

  if (ImGui::Button("-", ImVec2(botao, ImGui::GetFrameHeight()))) {
    *s.value = std::clamp(*s.value - passo, s.minV, s.maxV);
    alterou = true;
  }

  ImGui::SameLine();
  float inicioTrilho = ImGui::GetCursorPosX();
  ImGui::SetNextItemWidth(trilho);
  if (ImGui::SliderFloat("##Trilho", s.value, s.minV, s.maxV, "",
                        ImGuiSliderFlags_AlwaysClamp | ImGuiSliderFlags_NoInput)) {
    alterou = true;
  }

  ImGui::SameLine();
  if (ImGui::Button("+", ImVec2(botao, ImGui::GetFrameHeight()))) {
    *s.value = std::clamp(*s.value + passo, s.minV, s.maxV);
    alterou = true;
  }

  // Preserva o texto enquanto o usuário digita.
  if (!entrada.editando || alterou) {
    formatarNumero(entrada.texto, sizeof(entrada.texto), *s.value, formato);
  }

  ImGui::SameLine();
  ImGui::SetNextItemWidth(campo);
  bool confirmou = ImGui::InputText("##Valor", entrada.texto, sizeof(entrada.texto),
    ImGuiInputTextFlags_AutoSelectAll | ImGuiInputTextFlags_EnterReturnsTrue
      | ImGuiInputTextFlags_CallbackCharFilter, filtrarNumero);
  bool terminou = ImGui::IsItemDeactivatedAfterEdit();
  entrada.editando = ImGui::IsItemActive();

  // Aplica ao pressionar Enter ou sair do campo.
  if ((confirmou || terminou) && !alterou) {
    char numero[32];
    std::snprintf(numero, sizeof(numero), "%s", entrada.texto);
    for (size_t i = 0; numero[i] != '\0'; i++) {
      if (numero[i] == ',') numero[i] = '.';
    }
    char *fim = nullptr;
    float valor = std::strtof(numero, &fim);

    if (fim != numero && *fim == '\0' && std::isfinite(valor)) {
      *s.value = std::clamp(valor, s.minV, s.maxV);
      alterou = true;
    }
  }

  if (ImGui::IsItemHovered()) {
    ImGui::SetTooltip("Digite o valor e pressione Enter.\nValores fora dos limites são ajustados.");
  }

  char minimo[32], maximo[32];
  formatarNumero(minimo, sizeof(minimo), s.minV, formato);
  formatarNumero(maximo, sizeof(maximo), s.maxV, formato);
  ImGui::SetCursorPosX(inicioTrilho);
  ImGui::TextDisabled("%s", minimo);
  ImGui::SameLine(inicioTrilho + trilho - ImGui::CalcTextSize(maximo).x);
  ImGui::TextDisabled("%s", maximo);

  if (alterou) atualizarLuz();
  ImGui::PopID();
}

// Marca a superfície escolhida com a cor amarela.
void botaoSuperficie(const char *nome, Cena opcao, float largura) {
  bool selecionada = cena == opcao;
  ImGui::PushStyleColor(ImGuiCol_Button, selecionada
    ? ImVec4(0.95f, 0.67f, 0.18f, 1.0f) : ImVec4(0.20f, 0.21f, 0.23f, 1.0f));
  ImGui::PushStyleColor(ImGuiCol_Text, selecionada
    ? ImVec4(0.06f, 0.06f, 0.06f, 1.0f) : ImVec4(0.95f, 0.95f, 0.95f, 1.0f));
  ImGui::PushStyleColor(ImGuiCol_ButtonHovered, selecionada
    ? ImVec4(1.0f, 0.77f, 0.30f, 1.0f) : ImVec4(0.38f, 0.30f, 0.15f, 1.0f));
  if (ImGui::Button(nome, ImVec2(largura, 23.0f)) && !selecionada) {
    selecionarCena(opcao);
  }
  ImGui::PopStyleColor(3);
}

void desenharPainel() {
  // A largura é fixa e a altura acompanha o conteúdo.
  ImGui::SetNextWindowPos(ImVec2(12.0f, 12.0f), ImGuiCond_Always);
  ImGui::SetNextWindowSize(ImVec2(240.0f, 0.0f), ImGuiCond_Always);
  ImGuiWindowFlags flags = ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize
    | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings
    | ImGuiWindowFlags_AlwaysAutoResize;

  if (ImGui::Begin("Controles do CalcRender", nullptr, flags)) {
    ImGui::TextUnformatted("Superfície");
    float largura = (ImGui::GetContentRegionAvail().x
      - ImGui::GetStyle().ItemSpacing.x) * 0.5f;
    botaoSuperficie("Esfera", Cena::Esfera, largura);
    ImGui::SameLine();
    botaoSuperficie("Gaussiana", Cena::Gaussiana, largura);

    ImGui::Separator();
    ImGui::TextUnformatted("Posição da luz");
    desenharControleLuz(0, "Azimute (rad)", "Gira a luz ao redor do objeto.", 0.05f, "%.2f");
    desenharControleLuz(1, "Elevação (rad)", "Move a luz para cima ou para baixo.", 0.05f, "%.2f");
    desenharControleLuz(2, "Distância", "Aproxima ou afasta a fonte de luz.", 25.0f, "%.0f");

    ImGui::Separator();
    ImGui::TextUnformatted("Visualização");
    ImGui::Checkbox("Plano cartesiano", &mostrarCartesiano);
    ImGui::Checkbox("Feixe de luz", &mostrarRaios);
    ImGui::Checkbox("Calculos no ponto", &mostrarCalculo);
    ImGui::TextDisabled("Arraste ou digite um valor.");
  }

  ImGui::End();

  desenharCalculos();
}

// ============================================================
// MAIN
// Executa o programa.
// ============================================================

int main() {
  //criarRaios();
  // Usa os valores iniciais dos três sliders para posicionar a luz.
  calcularLuz();

  // Mantém a aplicação em execução enquanto a janela
  // não receber um pedido de encerramento.
  while (!glfwWindowShouldClose(engine.window)) {

    // Limpa a tela e prepara as matrizes.
    if (!engine.run()) {
      continue;
    }

    // Lê os controles antes de desenhar a cena.
    ImGui_ImplOpenGL2_NewFrame();
    ImGui_ImplGlfw_NewFrame();
    ImGui::NewFrame();
    desenharPainel();

    // Atualiza o ponto selecionado.
    moverPonto(engine.dt);

    // Desenha a superfície selecionada.
    if (cena == Cena::Esfera) {
      sphere.draw(lightPos, usarLambert);
    } else {
      desenharGaussiana();
    }

    if (mostrarCartesiano) {
      // Comente esta linha para esconder a grade.
      desenharGrade();

      // Comente esta linha para esconder os eixos e suas letras.
      desenharEixos();
    }

    // Desenha e movimenta os raios.
    for (auto &raio : raios) {
      if (mostrarRaios) {
        raio.draw();
      }

      if (!pausado) {
        raio.step(engine.dt);
      }
    }

    // Desenha o plano tangente e a normal.
    desenharEstudo();

    desenharFeixe();
    desenharLuz();

    // Desenho antigo dos sliders, mantido para comparação.
    /*
    int ww, wh;
    glfwGetWindowSize(engine.window, &ww, &wh);
    for (auto &s : sliders) s.draw(ww, wh);
    */

    // Mostra o painel por cima da cena.
    ImGui::Render();
    ImGui_ImplOpenGL2_RenderDrawData(ImGui::GetDrawData());

    // Apresenta o quadro desenhado na janela.
    glfwSwapBuffers(engine.window);

    // Processa eventos, como o fecho da janela.
    glfwPollEvents();
  }

  // Liberta os recursos utilizados pela aplicação.
  ImGui_ImplOpenGL2_Shutdown();
  ImGui_ImplGlfw_Shutdown();
  ImGui::DestroyContext();

  glfwDestroyWindow(engine.window);
  glfwTerminate();

  return 0;
}
