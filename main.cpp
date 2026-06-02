#include <cinolib/meshes/meshes.h>
#include <cinolib/tetgen_wrap.h>
#include <cinolib/gl/glcanvas.h>
#include <cinolib/gl/volume_mesh_controls.h>
#include <cinolib/gl/surface_mesh_controls.h>

using namespace cinolib;

int main(int argc, char **argv) {

    //arg check
    if(argc > 3 || argc < 2) {
        std::cerr << "Usage: " << argv[0] << " [model_path.mesh] [scaffold_path.obj]" << std::endl;
        return 1;
    }

    //get default scaffold path
    std::string directory = get_file_path(__FILE__);
    std::string scaff_path = directory + "/box_ascii.obj";

    DrawableTetmesh<> model(argv[1]);
    DrawableTrimesh<> scaff(argc == 3 ? argv[2] : scaff_path.c_str());

    //resize the model
    scaff.scale(model.bbox().delta_x() / scaff.bbox().delta_x() * 1.1, model.bbox().delta_y() / scaff.bbox().delta_y() * 1.1, model.bbox().delta_z() / scaff.bbox().delta_z() * 1.1);
    scaff.translate(model.bbox().center() - scaff.bbox().center());
    scaff.updateGL();

    //export the model srf
    uint num_tet_verts = model.num_verts();
    DrawableTrimesh<> model_srf;
    std::unordered_map<uint,uint> m2srf_vmap, srf2m_vmap;
    export_surface(model, model_srf, m2srf_vmap, srf2m_vmap);

    //srf scaffold base
    std::vector<vec3d> verts = model_srf.vector_verts();
    std::vector<std::vector<uint>> polys = model_srf.vector_polys();
    uint num_verts = verts.size();

    //append the scaffolding mesh to the model mesh
    for(uint vid = 0; vid < scaff.num_verts(); vid++)
        verts.emplace_back(scaff.vert(vid));
    for(uint pid = 0; pid < scaff.num_polys(); pid++) {
        polys.emplace_back(scaff.poly_verts_id(pid));
        for(uint &vid : polys.back()) vid += num_verts;
    }

    //get the hole seed to not fill the whole space (just the gap between the model and the scaffold)
    DrawableTrimesh<> scf_srf(verts, polys);
    std::vector<vec3d> hole_seeds;
    for(uint vid = 0; vid < model.num_verts() && hole_seeds.empty(); vid++)
        if(!model.vert_is_on_srf(vid))
            hole_seeds.emplace_back(model.vert(vid));
    DrawableTetmesh<> scf_tet;
    tetgen_wrap(scf_srf, hole_seeds, "Yq3", scf_tet);
    scf_tet.updateGL();

    //merge models
    DrawableTetmesh<> result = model;
    for(uint vid = num_verts; vid < scf_tet.num_verts(); vid++)
        result.vert_add(scf_tet.vert(vid));
    for(uint pid = 0; pid < scf_tet.num_polys(); pid++) {
        std::vector<uint> tet = scf_tet.poly_verts_id(pid);
        for(uint &vid : tet) if(vid >= num_verts) vid += num_tet_verts - num_verts; else vid = srf2m_vmap[vid];
        uint t = result.poly_add(tet);
        result.poly_data(t).color = Color::PASTEL_ORANGE();
    }
    result.updateGL();

    //gui setup
    GLcanvas gui;
    gui.push(&model);
    gui.push(new VolumeMeshControls<DrawableTetmesh<>>(&model, &gui, "Model input"));
    gui.push(&scf_srf);
    gui.push(new SurfaceMeshControls<DrawableTrimesh<>>(&scf_srf, &gui, "Scaffold srf"));
    gui.push(&scf_tet);
    gui.push(new VolumeMeshControls<DrawableTetmesh<>>(&scf_tet, &gui, "Scaffold tet"));
    gui.push(&result);
    gui.push(new VolumeMeshControls<DrawableTetmesh<>>(&result, &gui, "Result"));
    //visibility
    model.show_mesh(false);
    scf_srf.show_mesh(false);
    scf_tet.show_mesh(false);

    gui.callback_app_controls = [&]() {

        static bool show_model = false;
        static bool show_scf_srf = false;
        static bool show_scf_tet = false;
        static bool show_result = true;
        if(ImGui::Checkbox("Show Model", &show_model)) model.show_mesh(show_model);
        if(ImGui::Checkbox("Show Scaffold", &show_scf_srf)) scf_srf.show_mesh(show_scf_srf);
        if(ImGui::Checkbox("Show Combined", &show_scf_tet)) scf_tet.show_mesh(show_scf_tet);
        if(ImGui::Checkbox("Show Result", &show_result)) result.show_mesh(show_result);

    };

    return gui.launch();
}