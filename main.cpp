
#include<windows.h>
#ifdef __APPLE__
#include <GLUT/glut.h>
#else
#include <GL/glut.h>
#endif

#include <stdlib.h>
#include <iostream>
#include <fstream>
#include <sstream>
#include <vector>
#include <string>
#include <map>
#include <cmath>
#include <algorithm>

using namespace std;

struct Vec3 { float x, y, z; };
struct Color { float r, g, b; };
struct Triangle { Vec3 a, b, c; Color color; };
struct Model {
    vector<Triangle> triangles;
    bool loaded = false;
    Vec3 size = {0, 0, 0};
};

Vec3 subtractVec(const Vec3& a, const Vec3& b) {
    return {a.x-b.x, a.y-b.y, a.z-b.z};
}
Vec3 crossVec(const Vec3& a, const Vec3& b) {
    return {a.y*b.z-a.z*b.y, a.z*b.x-a.x*b.z, a.x*b.y-a.y*b.x};
}
void normalizeVec(Vec3& v) {
    float len = sqrt(v.x*v.x + v.y*v.y + v.z*v.z);
    if (len > 0.000001f) { v.x/=len; v.y/=len; v.z/=len; }
}

string directoryOf(const string& path) {
    size_t p = path.find_last_of("/\\");
    return (p == string::npos) ? "" : path.substr(0, p+1);
}

map<string, Color> loadMTL(const string& path) {
    map<string, Color> materials;
    ifstream file(path.c_str());
    if (!file.is_open()) {
        cerr << "Warning: couldn't open material file: " << path << endl;
        return materials;
    }

    string line, currentName;
    Color currentColor = {0.75f, 0.75f, 0.75f};
    while (getline(file, line)) {
        stringstream ss(line);
        string tag;
        ss >> tag;
        if (tag == "newmtl") {
            if (!currentName.empty()) materials[currentName] = currentColor;
            ss >> currentName;
            currentColor = {0.75f, 0.75f, 0.75f};
        } else if (tag == "Kd") {
            ss >> currentColor.r >> currentColor.g >> currentColor.b;
        }
    }
    if (!currentName.empty()) materials[currentName] = currentColor;
    return materials;
}

int objVertexIndex(const string& token, int vertexCount) {
    size_t slash = token.find('/');
    string indexText = token.substr(0, slash);
    int index = atoi(indexText.c_str());
    if (index < 0) index = vertexCount + index;
    else index -= 1;
    return index;
}

bool loadOBJ(const string& path, Model& model) {
    ifstream file(path.c_str());
    if (!file.is_open()) {
        cerr << "ERROR: Cannot open OBJ file: " << path << endl;
        return false;
    }

    vector<Vec3> vertices;
    vector<Triangle> rawTriangles;
    map<string, Color> materials;
    Color defaultColor = {0.72f, 0.72f, 0.72f};
    Color activeColor = defaultColor;
    string activeMaterial;
    string line;

    while (getline(file, line)) {
        stringstream ss(line);
        string tag;
        ss >> tag;

        if (tag == "mtllib") {
            string mtlName;
            ss >> mtlName;
            map<string, Color> loaded = loadMTL(directoryOf(path) + mtlName);
            materials.insert(loaded.begin(), loaded.end());
        }
        else if (tag == "v") {
            Vec3 v;
            if (ss >> v.x >> v.y >> v.z) vertices.push_back(v);
        }
        else if (tag == "usemtl") {
            ss >> activeMaterial;
            map<string, Color>::iterator it = materials.find(activeMaterial);
            activeColor = (it != materials.end()) ? it->second : defaultColor;
        }
        else if (tag == "f") {
            vector<int> face;
            string item;
            while (ss >> item) {
                int index = objVertexIndex(item, (int)vertices.size());
                if (index >= 0 && index < (int)vertices.size()) face.push_back(index);
            }
            if (face.size() >= 3) {
                for (size_t i = 1; i + 1 < face.size(); ++i) {
                    Triangle t;
                    t.a = vertices[face[0]];
                    t.b = vertices[face[i]];
                    t.c = vertices[face[i+1]];
                    t.color = activeColor;
                    rawTriangles.push_back(t);
                }
            }
        }
    }
    file.close();

    if (vertices.empty() || rawTriangles.empty()) {
        cerr << "ERROR: OBJ has no usable geometry: " << path << endl;
        return false;
    }

    // Center each model on X/Z and place its lowest point at Y=0.
    float minX=vertices[0].x, maxX=vertices[0].x;
    float minY=vertices[0].y, maxY=vertices[0].y;
    float minZ=vertices[0].z, maxZ=vertices[0].z;
    for (const Vec3& v : vertices) {
        minX=min(minX,v.x); maxX=max(maxX,v.x);
        minY=min(minY,v.y); maxY=max(maxY,v.y);
        minZ=min(minZ,v.z); maxZ=max(maxZ,v.z);
    }
    float centerX=(minX+maxX)*0.5f;
    float centerZ=(minZ+maxZ)*0.5f;

    for (Triangle& t : rawTriangles) {
        Vec3* points[3] = {&t.a, &t.b, &t.c};
        for (int i=0; i<3; ++i) {
            points[i]->x -= centerX;
            points[i]->y -= minY;
            points[i]->z -= centerZ;
        }
    }

    model.triangles.swap(rawTriangles);
    model.size = {maxX-minX, maxY-minY, maxZ-minZ};
    model.loaded = true;
    cout << "Loaded " << path << " | vertices: " << vertices.size()
         << " | triangles: " << model.triangles.size() << endl;
    return true;
}

Model lighthouse, house, cloud1, cloud2;
Model dolphinLeft, dolphinRight, hotel, ship;

void drawModel(const Model& model, float x, float y, float z, float scale=1.0f, float rotateY=0.0f) {
    if (!model.loaded) return;

    glPushMatrix();
    glTranslatef(x, y, z);
    glRotatef(rotateY, 0, 1, 0);
    glScalef(scale, scale, scale);

    glBegin(GL_TRIANGLES);
    for (const Triangle& t : model.triangles) {
        Vec3 n = crossVec(subtractVec(t.b,t.a), subtractVec(t.c,t.a));
        normalizeVec(n);
        glNormal3f(n.x,n.y,n.z);
        glColor3f(t.color.r,t.color.g,t.color.b);
        glVertex3f(t.a.x,t.a.y,t.a.z);
        glVertex3f(t.b.x,t.b.y,t.b.z);
        glVertex3f(t.c.x,t.c.y,t.c.z);
    }
    glEnd();
    glPopMatrix();
}

void drawSea() {
    glDisable(GL_LIGHTING);
    glColor3f(0.035f, 0.34f, 0.62f);
    glBegin(GL_QUADS);
    glVertex3f(-100, -0.15f, -75);
    glVertex3f( 100, -0.15f, -75);
    glVertex3f( 100, -0.15f,   0);
    glVertex3f(-100, -0.15f,   0);
    glEnd();

    // A lighter strip near the shore.
    glColor3f(0.20f, 0.65f, 0.78f);
    glBegin(GL_QUADS);
    glVertex3f(-100, -0.10f, -1.4f);
    glVertex3f( 100, -0.10f, -1.4f);
    glVertex3f( 100, -0.10f,  0.0f);
    glVertex3f(-100, -0.10f,  0.0f);
    glEnd();
}

void drawBeach() {
    glDisable(GL_LIGHTING);
    glColor3f(0.84f, 0.72f, 0.49f);
    glBegin(GL_QUADS);
    glVertex3f(-100, -0.05f, 0);
    glVertex3f( 100, -0.05f, 0);
    glVertex3f( 100, -0.05f, 55);
    glVertex3f(-100, -0.05f, 55);
    glEnd();
}

void drawSun() {
    glDisable(GL_LIGHTING);
    glColor3f(1.0f, 0.82f, 0.18f);
    glPushMatrix();
    glTranslatef(-38, 31, -62);
    glutSolidSphere(4.2, 32, 24);
    glPopMatrix();
}

void drawSimpleCloud(float x, float y, float z) {
    glDisable(GL_LIGHTING);
    glColor3f(0.96f, 0.98f, 1.0f);
    glPushMatrix();
    glTranslatef(x,y,z);
    glPushMatrix(); glTranslatef(-2.0f,0,0); glutSolidSphere(2.0,20,16); glPopMatrix();
    glPushMatrix(); glTranslatef(0.0f,0.9f,0); glutSolidSphere(2.5,20,16); glPopMatrix();
    glPushMatrix(); glTranslatef(2.2f,0,0); glutSolidSphere(1.9,20,16); glPopMatrix();
    glPopMatrix();
}

void setupLighting() {
    glEnable(GL_LIGHTING);
    glEnable(GL_LIGHT0);
    glEnable(GL_COLOR_MATERIAL);
    glColorMaterial(GL_FRONT_AND_BACK, GL_AMBIENT_AND_DIFFUSE);
    GLfloat ambient[] = {0.48f,0.48f,0.48f,1.0f};
    GLfloat diffuse[] = {0.85f,0.85f,0.85f,1.0f};
    GLfloat position[] = {-25.0f,45.0f,30.0f,1.0f};
    glLightfv(GL_LIGHT0,GL_AMBIENT,ambient);
    glLightfv(GL_LIGHT0,GL_DIFFUSE,diffuse);
    glLightfv(GL_LIGHT0,GL_POSITION,position);
    glEnable(GL_NORMALIZE);
}

void display() {
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();

    gluLookAt(0, 29, 78, 0, 9, -13, 0, 1, 0);

    // Static environment
    drawSea();
    drawBeach();
    drawSun();

    // Imported OBJ models. Each model is centered on its own base by the loader.
    setupLighting();
    drawModel(cloud1, -23, 25, -43, 0.85f);
    drawModel(cloud2,  23, 28, -48, 0.85f);

    drawModel(lighthouse, -43, 0, 7, 0.85f);
    drawModel(house,       13, 0, 19, 1.0f);
    drawModel(hotel,       36, 0, 18, 1.0f);

    drawModel(ship, 0, 0.15f, -28, 1.0f);

    // Place dolphins close to the water; one faces the opposite direction.
    drawModel(dolphinLeft,  -10, 0.15f, -5, 1.0f, 0.0f);
    drawModel(dolphinRight,  10, 0.15f, -9, 1.0f, 180.0f);

    glutSwapBuffers();
}

void reshape(int w, int h) {
    if (h == 0) h = 1;
    glViewport(0,0,w,h);
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    gluPerspective(48.0, (double)w/(double)h, 1.0, 400.0);
    glMatrixMode(GL_MODELVIEW);
}

void keyboard(unsigned char key, int, int) {
    if (key == 27 || key == 'q' || key == 'Q') exit(0);
}

void initScene() {
    glClearColor(0.48f, 0.76f, 0.94f, 1.0f);
    glEnable(GL_DEPTH_TEST);
    glShadeModel(GL_SMOOTH);

    // Keep the OBJ and matching MTL files together inside the Models folder.
    loadOBJ("Models/lighthouse.obj", lighthouse);
    loadOBJ("Models/house.obj", house);
    loadOBJ("Models/cloud1.obj", cloud1);
    loadOBJ("Models/cloud2.obj", cloud2);
    loadOBJ("Models/dolphinLeft.obj", dolphinLeft);
    loadOBJ("Models/dolphinRight.obj", dolphinRight);
    loadOBJ("Models/hotel.obj", hotel);
    loadOBJ("Models/ship.obj", ship);
}

int main(int argc, char** argv) {
    glutInit(&argc, argv);
    glutInitDisplayMode(GLUT_DOUBLE | GLUT_RGB | GLUT_DEPTH);
    glutInitWindowSize(1280, 800);
    glutInitWindowPosition(80, 50);
    glutCreateWindow("Tropical Beach - First Static Scene");

    initScene();
    glutDisplayFunc(display);
    glutReshapeFunc(reshape);
    glutKeyboardFunc(keyboard);
    glutMainLoop();
    return 0;
}
