// Offline authoring helper. The reference geometry, weights, and materials
// never enter the new shape. Preserve the local skeleton's exact bind matrices.
#include <fbxsdk.h>
#include <fstream>
#include <iostream>
#include <iomanip>
#include <string>
#include <map>
#include <vector>
#include <stdexcept>
using namespace std;

static void require(bool ok,const char* msg){ if(!ok) throw runtime_error(msg); }
struct Link { FbxNode* bone; FbxAMatrix world; };
int main(int argc,char** argv) try {
    FbxManager* sdk=FbxManager::Create();
    sdk->SetIOSettings(FbxIOSettings::Create(sdk,IOSROOT));
    auto* scene=FbxScene::Create(sdk,"CourierRig");
    auto* reader=FbxImporter::Create(sdk,"input");
    require(reader->Initialize("Reference.fbx",-1,sdk->GetIOSettings()),"Open reference");
    require(reader->Import(scene),"Read reference");
    reader->Destroy();
    FbxNode* actor=nullptr;
    for(int i=0;i<scene->GetNodeCount();i++){
        auto* node=scene->GetNode(i);
        if(node->GetMesh()){
            require(!actor,"Export exactly one LOD");
            actor=node;
        }
    }
    require(actor!=nullptr,"No mesh node");
    auto* source=actor->GetMesh();
    auto* sk=static_cast<FbxSkin*>(source->GetDeformer(0,FbxDeformer::eSkin));
    require(sk && sk->GetClusterCount(),"Missing bindings");
    FbxAMatrix bind;
    map<string,Link> links;
    for(int i=0;i<sk->GetClusterCount();++i){
        auto* cluster=sk->GetCluster(i);
        cluster->GetTransformMatrix(bind);
        auto* bone=cluster->GetLink();
        FbxAMatrix pose;
        cluster->GetTransformLinkMatrix(pose);
        links[bone->GetName()]={bone,pose};
    }
    // Include unweighted animation parents as individual attachment sites.
    for(int i=0;i<scene->GetNodeCount();++i){
        auto* node=scene->GetNode(i);
        if(!node->GetSkeleton() || links.count(node->GetName())) continue;
        links[node->GetName()]={node,node->EvaluateGlobalTransform()};
    }
    if(argc==1){
        ofstream out("Pose.txt");
        out<<setprecision(12);
        for(auto& [name,link]:links){
            auto p=link.world.GetT();
            out<<name<<" "<<p[0]<<" "<<p[1]<<" "<<p[2]<<"\n";
        }
        cout<<"Binding transforms: "<<links.size()<<"\n";
        return 0;
    }
    require(string(argv[1])=="build","Unknown action");
    ifstream in("Courier.mesh");
    int verts=0,faces=0,coats=0;
    in>>verts>>faces>>coats;
    require(verts>1000 && faces>1000 && coats>1,"Source mesh missing");
    actor->RemoveAllMaterials();
    while(scene->GetMaterialCount()) scene->GetMaterial(0)->Destroy();
    while(scene->GetTextureCount()) scene->GetTexture(0)->Destroy();
    actor->SetName("SK_Courier");
    auto* mesh=FbxMesh::Create(scene,"SK_Courier");
    actor->SetNodeAttribute(mesh);
    source->Destroy();
    auto* skin=FbxSkin::Create(scene,"CourierBind");
    map<string,FbxCluster*> clusters;
    for(auto& [name,link]:links){
        auto* c=FbxCluster::Create(scene,name.c_str());
        c->SetLink(link.bone);
        c->SetLinkMode(FbxCluster::eNormalize);
        c->SetTransformMatrix(bind);
        c->SetTransformLinkMatrix(link.world);
        clusters.emplace(name,c);
        skin->AddCluster(c);
    }
    mesh->AddDeformer(skin);
    while(scene->GetPoseCount()){
        auto* prior=scene->GetPose(0);
        scene->RemovePose(prior);
        prior->Destroy();
    }
    auto* pose=FbxPose::Create(scene,"Courier");
    pose->SetIsBindPose(true);
    pose->Add(actor,FbxMatrix(bind));
    for(auto& [name,link]:links) pose->Add(link.bone,FbxMatrix(link.world));
    scene->AddPose(pose);
    auto* smoothing=mesh->CreateElementSmoothing();
    smoothing->SetMappingMode(FbxLayerElement::eByPolygon);
    smoothing->SetReferenceMode(FbxLayerElement::eDirect);
    auto* mat=mesh->CreateElementMaterial();
    mat->SetMappingMode(FbxLayerElement::eByPolygon);
    mat->SetReferenceMode(FbxLayerElement::eIndexToDirect);
    for(int i=0;i<coats;i++){
        string label;
        double r,g,b;
        in>>label>>r>>g>>b;
        auto* paint=FbxSurfacePhong::Create(scene,label.c_str());
        paint->Diffuse.Set(FbxDouble3(r,g,b));
        actor->AddMaterial(paint);
    }
    auto* normals=mesh->CreateElementNormal();
    auto* uv=mesh->CreateElementUV("UV0");
    normals->SetMappingMode(FbxLayerElement::eByControlPoint);
    normals->SetReferenceMode(FbxLayerElement::eDirect);
    uv->SetMappingMode(FbxLayerElement::eByControlPoint);
    uv->SetReferenceMode(FbxLayerElement::eDirect);
    mesh->InitControlPoints(verts);
    const auto inv=bind.Inverse();
    for(int i=0;i<verts;i++){
        string name;
        double x,y,z,nx,ny,nz,s,t;
        in>>name>>x>>y>>z>>nx>>ny>>nz>>s>>t;
        require(in.good() && clusters.count(name),"Invalid skin vertex");
        mesh->SetControlPointAt(inv.MultT(FbxVector4(x,y,z)),i);
        clusters.at(name)->AddControlPointIndex(i,1.);
        normals->GetDirectArray().Add(inv.MultT(FbxVector4(nx,ny,nz))-inv.GetT());
        uv->GetDirectArray().Add(FbxVector2(s,t));
    }
    for(int i=0;i<faces;i++){
        int a,b,c,material;
        in>>a>>b>>c>>material;
        require(!in.fail() && material>=0 && material<coats,"Invalid face");
        smoothing->GetDirectArray().Add(1);
        mesh->BeginPolygon(material,-1,-1,false);
        mesh->AddPolygon(a);
        mesh->AddPolygon(b);
        mesh->AddPolygon(c);
        mesh->EndPolygon();
    }
    auto* writer=FbxExporter::Create(sdk,"output");
    require(writer->Initialize("SK_Courier.fbx",-1,sdk->GetIOSettings()),"Initialize exporter");
    require(writer->Export(scene),"FBX write");
    cout<<"Courier authored vertices="<<verts<<" faces="<<faces<<" materials="<<coats<<"\n";
    writer->Destroy();
    sdk->Destroy();
    return 0;
}catch(const exception& error){
    cerr<<error.what()<<"\n";
    return 1;
}
