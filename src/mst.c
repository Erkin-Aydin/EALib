#include "mst.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <omp.h>

typedef struct {
    int u;
    int v;
    double weight;
} Edge;

/* Helper to write MST to file: <algoname>_<mtxname>_mst.txt */
static void write_mst_to_file(const char* algoname, const char* mtxname, double total_weight, const Edge* mst_edges, int count)
{
    if (!mtxname || mtxname[0] == '\0')
    {
        return;
    }

    char filename[512];
    snprintf(filename, sizeof(filename), "%s_%s_mst.txt", algoname, mtxname);
    FILE* f = fopen(filename, "w");
    if (!f)
    {
        perror("Failed to open output file");
        return;
    }

    fprintf(f, "%.6f\n", total_weight);
    for (int i = 0; i < count; i++)
    {
        if (mst_edges[i].u < mst_edges[i].v)
            fprintf(f, "%d, %d\n", mst_edges[i].u, mst_edges[i].v);
        else
            fprintf(f, "%d, %d\n", mst_edges[i].v, mst_edges[i].u);
    }
    fclose(f);
}

/* CLRS Ch. 23.2: MST-KRUSKAL(G, w) */
double mst_kruskal(struct csrdata* csr, const char* mtxname)
{
    if (!csr || csr->xadj_size <= 0 || !csr->xadj) return -1.0;
    int V = (int)csr->xadj_size;
    if (V == 1)
    {
        write_mst_to_file("kruskal", mtxname, 0.0, NULL, 0);
        return 0.0;
    }
    if (!csr->values || !csr->adj) return -1.0;

    int max_edges = csr->xadj[V];
    Edge* edges = (Edge*)malloc((size_t)(max_edges > 0 ? max_edges : 1) * sizeof(Edge));
    struct RecF64* sort_recs = (struct RecF64*)malloc((size_t)(max_edges > 0 ? max_edges : 1) * sizeof(struct RecF64));
    Edge* final_mst = (Edge*)malloc((size_t)(V - 1) * sizeof(Edge));
    if (!edges || !sort_recs || !final_mst)
    {
        free(edges); free(sort_recs); free(final_mst);
        return -1.0;
    }

    int E = 0;
    for (int u = 0; u < V; u++)
    {
        for (int j = csr->xadj[u]; j < csr->xadj[u + 1]; j++)
        {
            int v = csr->adj[j];
            if (u < v)
            {
                edges[E].u = u;
                edges[E].v = v;
                edges[E].weight = csr->values[j];
                sort_recs[E].key = edges[E].weight;
                sort_recs[E].data = (void*)&edges[E];
                E++;
            }
        }
    }

    radix_sort_recf64(sort_recs, (size_t)E);
    DisjointSetForest* dsf = dsf_init((size_t)V);
    if (!dsf)
    {
        free(edges); free(sort_recs); free(final_mst);
        return -1.0;
    }

    double mst_weight = 0.0;
    int edges_added = 0;

    for (int i = 0; i < E; i++)
    {
        Edge* current_edge = (Edge*)sort_recs[i].data;
        if (union_sets(dsf, (size_t)current_edge->u, (size_t)current_edge->v))
        {
            final_mst[edges_added++] = *current_edge;
            mst_weight += current_edge->weight;
            if (edges_added == V - 1) break;
        }
    }

    if (edges_added == V - 1)
    {
        write_mst_to_file("kruskal", mtxname, mst_weight, final_mst, edges_added);
    }

    dsf_free(dsf);
    free(edges); free(sort_recs); free(final_mst);
    return (edges_added == V - 1) ? mst_weight : -1.0;
}

/* CLRS Ch. 23.2: MST-PRIM(G, w, r) */
double mst_prim(struct csrdata* csr, const char* mtxname)
{
    if (!csr || csr->xadj_size <= 0 || !csr->xadj) return -1.0;
    int V = (int)csr->xadj_size;
    if (V == 1)
    {
        write_mst_to_file("prim", mtxname, 0.0, NULL, 0);
        return 0.0;
    }
    if (!csr->values || !csr->adj) return -1.0;

    int* in_mst = (int*)calloc((size_t)V, sizeof(int));
    Edge* final_mst = (Edge*)malloc((size_t)(V - 1) * sizeof(Edge));
    HeapRecF64* Q = heap_init_recf64((size_t)(csr->xadj[V] > 0 ? csr->xadj[V] : 16), 1);
    if (!in_mst || !final_mst || !Q)
    {
        heap_free_recf64(Q);
        free(in_mst); free(final_mst);
        return -1.0;
    }

    double mst_weight = 0.0;
    int edges_added = 0;
    in_mst[0] = 1;

    for (int j = csr->xadj[0]; j < csr->xadj[1]; j++)
    {
        struct RecF64 item;
        item.key = csr->values[j];
        uint64_t packed = ((uint64_t)0 << 32) | (uint32_t)csr->adj[j];
        item.data = (void*)(uintptr_t)packed;
        heap_insert_recf64(Q, item);
    }

    struct RecF64 min_edge;
    while (edges_added < V - 1 && heap_extract_recf64(Q, &min_edge))
    {
        uint64_t packed = (uint64_t)(uintptr_t)min_edge.data;
        int u_src = (int)(packed >> 32);
        int v_dst = (int)(packed & 0xFFFFFFFFU);

        if (in_mst[v_dst]) continue;

        in_mst[v_dst] = 1;
        final_mst[edges_added].u = u_src;
        final_mst[edges_added].v = v_dst;
        final_mst[edges_added].weight = min_edge.key;
        mst_weight += min_edge.key;
        edges_added++;

        for (int j = csr->xadj[v_dst]; j < csr->xadj[v_dst + 1]; j++)
        {
            int next_v = csr->adj[j];
            if (!in_mst[next_v])
            {
                struct RecF64 next_e;
                next_e.key = csr->values[j];
                uint64_t next_packed = ((uint64_t)(uint32_t)v_dst << 32) | (uint32_t)next_v;
                next_e.data = (void*)(uintptr_t)next_packed;
                heap_insert_recf64(Q, next_e);
            }
        }
    }

    if (edges_added == V - 1)
    {
        write_mst_to_file("prim", mtxname, mst_weight, final_mst, edges_added);
    }

    heap_free_recf64(Q);
    free(in_mst); free(final_mst);
    return (edges_added == V - 1) ? mst_weight : -1.0;
}

double mst_sollin(struct csrdata* csr, const char* mtxname)
{
    if (!csr || csr->xadj_size <= 0 || !csr->xadj) return -1.0;
    int V = (int)csr->xadj_size;
    if (V == 1)
    {
        write_mst_to_file("sollin", mtxname, 0.0, NULL, 0);
        return 0.0;
    }
    if (!csr->values || !csr->adj) return -1.0;

    DisjointSetForest* dsf = dsf_init((size_t)V);
    Edge* cheapest = (Edge*)malloc((size_t)V * sizeof(Edge));
    Edge* final_mst = (Edge*)malloc((size_t)(V - 1) * sizeof(Edge));
    if (!dsf || !cheapest || !final_mst)
    {
        dsf_free(dsf);
        free(cheapest); free(final_mst);
        return -1.0;
    }

    double mst_weight = 0.0;
    int num_components = V;
    int total_edges_added = 0;

    while (num_components > 1)
    {
        int merges_in_phase = 0;
        for (int i = 0; i < V; i++) cheapest[i].u = -1;

        for (int u = 0; u < V; u++)
        {
            size_t set_u = dsf->p[u];
            while (set_u != dsf->p[set_u]) set_u = dsf->p[set_u];

            for (int j = csr->xadj[u]; j < csr->xadj[u + 1]; j++)
            {
                int v = csr->adj[j];
                size_t set_v = dsf->p[v];
                while (set_v != dsf->p[set_v]) set_v = dsf->p[set_v];

                if (set_u == set_v) continue;

                double w = csr->values[j];
                if (cheapest[set_u].u == -1 || w < cheapest[set_u].weight)
                {
                    cheapest[set_u].u = u;
                    cheapest[set_u].v = v;
                    cheapest[set_u].weight = w;
                }
            }
        }

        for (int i = 0; i < V; i++)
        {
            if (cheapest[i].u != -1)
            {
                if (union_sets(dsf, (size_t)cheapest[i].u, (size_t)cheapest[i].v))
                {
                    final_mst[total_edges_added++] = cheapest[i];
                    mst_weight += cheapest[i].weight;
                    num_components--;
                    merges_in_phase++;
                }
            }
        }
        if (merges_in_phase == 0) break;

        for (int i = 0; i < V; i++)
        {
            size_t root = (size_t)i;
            while (root != dsf->p[root]) root = dsf->p[root];
            dsf->p[i] = root;
        }
    }

    if (total_edges_added == V - 1)
    {
        write_mst_to_file("sollin", mtxname, mst_weight, final_mst, total_edges_added);
    }

    free(cheapest); free(final_mst);
    dsf_free(dsf);
    return (num_components == 1) ? mst_weight : -1.0;
}

double mst_sollin_omp(struct csrdata* csr, int num_threads, const char* mtxname)
{
    if (!csr || csr->xadj_size <= 0 || !csr->xadj) return -1.0;
    int V = (int)csr->xadj_size;
    if (V == 1)
    {
        write_mst_to_file("sollin_omp", mtxname, 0.0, NULL, 0);
        return 0.0;
    }
    if (!csr->values || !csr->adj) return -1.0;

    int T = (num_threads > 0) ? num_threads : omp_get_max_threads();
    if (T < 1) T = 1;

    DisjointSetForest* dsf = dsf_init((size_t)V);
    Edge* cheapest = (Edge*)malloc((size_t)V * sizeof(Edge));
    Edge* local_cheapest = (Edge*)malloc((size_t)T * (size_t)V * sizeof(Edge));
    Edge* final_mst = (Edge*)malloc((size_t)(V - 1) * sizeof(Edge));
    size_t* next_p = (size_t*)malloc((size_t)V * sizeof(size_t));

    if (!dsf || !cheapest || !local_cheapest || !final_mst || !next_p)
    {
        dsf_free(dsf);
        free(cheapest); free(local_cheapest); free(final_mst); free(next_p);
        return -1.0;
    }

    double mst_weight = 0.0;
    int num_components = V;
    int total_edges_added = 0;

    while (num_components > 1)
    {
        int merges_in_phase = 0;

        #pragma omp parallel num_threads(T)
        {
            int tid = omp_get_thread_num();
            int actual_threads = omp_get_num_threads();
            Edge* my_cheapest = local_cheapest + (size_t)tid * (size_t)V;

            for (int i = 0; i < V; i++)
            {
                my_cheapest[i].u = -1;
            }

            /* dsf->p is fully flattened and read-only during this loop */
            #pragma omp for schedule(guided)
            for (int u = 0; u < V; u++)
            {
                size_t set_u = dsf->p[u];

                for (int j = csr->xadj[u]; j < csr->xadj[u + 1]; j++)
                {
                    int v = csr->adj[j];
                    size_t set_v = dsf->p[v];

                    if (set_u == set_v) continue;

                    double weight = csr->values[j];
                    if (my_cheapest[set_u].u == -1 || weight < my_cheapest[set_u].weight)
                    {
                        my_cheapest[set_u].u = u;
                        my_cheapest[set_u].v = v;
                        my_cheapest[set_u].weight = weight;
                    }
                }
            }

            /* Lock-free reduction across thread-local arrays */
            #pragma omp for schedule(static)
            for (int i = 0; i < V; i++)
            {
                Edge best;
                best.u = -1;
                best.v = -1;
                best.weight = 0.0;
                for (int t = 0; t < actual_threads; t++)
                {
                    Edge cand = local_cheapest[(size_t)t * (size_t)V + (size_t)i];
                    if (cand.u != -1 && (best.u == -1 || cand.weight < best.weight))
                    {
                        best = cand;
                    }
                }
                cheapest[i] = best;
            }
        }

        for (int i = 0; i < V; i++)
        {
            if (cheapest[i].u != -1)
            {
                if (union_sets(dsf, (size_t)cheapest[i].u, (size_t)cheapest[i].v))
                {
                    final_mst[total_edges_added++] = cheapest[i];
                    mst_weight += cheapest[i].weight;
                    num_components--;
                    merges_in_phase++;
                }
            }
        }

        if (merges_in_phase == 0) break;

        /* Race-free parallel path flattening via double buffering */
        #pragma omp parallel for num_threads(T) schedule(static)
        for (int i = 0; i < V; i++)
        {
            size_t root = (size_t)i;
            while (root != dsf->p[root]) root = dsf->p[root];
            next_p[i] = root;
        }
        size_t* tmp = dsf->p;
        dsf->p = next_p;
        next_p = tmp;
    }

    if (total_edges_added == V - 1)
    {
        write_mst_to_file("sollin_omp", mtxname, mst_weight, final_mst, total_edges_added);
    }

    free(next_p);
    free(local_cheapest);
    free(cheapest);
    free(final_mst);
    dsf_free(dsf);
    return (num_components == 1) ? mst_weight : -1.0;
}
